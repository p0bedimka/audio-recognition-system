#include "usb_mic.h"
#include "usb_gate.h"
#include "app_config.h"
#include "usbd_ioreq.h"
#include "usbd_ctlreq.h"
#include "usbd_audio.h"

#define MIC_EP_IN 0x81U
#define MIC_INTERFACE_CONTROL 0U
#define MIC_INTERFACE_STREAM 1U
#define MIC_CONFIG_DESC_SIZE 109U

typedef struct {
    volatile uint8_t alt_setting;
    volatile uint8_t busy;
} USB_MicStateTypeDef;

__attribute__ ((section
(
".dtcm_bss"
)
,
aligned (
32
)
)
)
static uint8_t mic_packet[34U];

static USB_MicStateTypeDef mic_state;
static volatile uint32_t set_interface_requests;
static volatile uint32_t set_interface_accepted;
static volatile uint32_t requested_alt;
static volatile uint32_t tx_attempts;
static volatile uint32_t tx_queued;
static volatile uint32_t tx_errors;
static volatile uint32_t data_in_callbacks;
static volatile uint32_t iso_incomplete;
static volatile uint32_t last_tx_status = UINT32_MAX;
static const uint8_t mic_sample_frequency[3U] = {0x80U, 0x3EU, 0x00U};
static uint8_t mic_set_frequency[3U];
static uint8_t mic_mute;
static uint8_t mic_interface_response;
static uint8_t mic_control_target;

enum {
    MIC_CONTROL_NONE = 0U,
    MIC_CONTROL_FREQUENCY,
    MIC_CONTROL_MUTE
};

static __ALIGN_BEGIN uint8_t mic_qualifier_descriptor[10U] __ALIGN_END = {
                                 10U, USB_DESC_TYPE_DEVICE_QUALIFIER,
                                 0x00U, 0x02U,
                                 0x00U, 0x00U, 0x00U,
                                 USB_MAX_EP0_SIZE,
                                 1U,
                                 0U
                             };

static __ALIGN_BEGIN uint8_t mic_config_descriptor[MIC_CONFIG_DESC_SIZE] __ALIGN_END = {
                                 9, USB_DESC_TYPE_CONFIGURATION, MIC_CONFIG_DESC_SIZE, 0, 2, 1, 0, 0x80, 50,

                                 9, USB_DESC_TYPE_INTERFACE, 0, 0, 0,
                                 USB_DEVICE_CLASS_AUDIO, 0x01, 0x00, 0,

                                 9, AUDIO_INTERFACE_DESCRIPTOR_TYPE, 0x01, 0x00, 0x01,
                                 0x27, 0, 1, 1,

                                 12, AUDIO_INTERFACE_DESCRIPTOR_TYPE, 0x02, 1,
                                 0x01, 0x02, 0x00, 1, 0, 0, 0, 0,

                                 9, AUDIO_INTERFACE_DESCRIPTOR_TYPE, 0x06, 2, 1, 1,
                                 0x01, 0, 0,

                                 9, AUDIO_INTERFACE_DESCRIPTOR_TYPE, 0x03, 3,
                                 0x01, 1, 0, 2, 0,

                                 9, USB_DESC_TYPE_INTERFACE, 1, 0, 0,
                                 USB_DEVICE_CLASS_AUDIO, 0x02, 0x00, 0,

                                 9, USB_DESC_TYPE_INTERFACE, 1, 1, 1,
                                 USB_DEVICE_CLASS_AUDIO, 0x02, 0x00, 0,

                                 7, AUDIO_INTERFACE_DESCRIPTOR_TYPE, 0x01, 3, 1,
                                 0x01, 0x00,

                                 11, AUDIO_INTERFACE_DESCRIPTOR_TYPE, 0x02, 0x01,
                                 0x01, 0x02, 16, 1, 0x80, 0x3E, 0x00,
                                 9, USB_DESC_TYPE_ENDPOINT, MIC_EP_IN, 0x09,
                                 34, 0, 1, 0, 0,
                                 7, AUDIO_ENDPOINT_DESCRIPTOR_TYPE, AUDIO_ENDPOINT_GENERAL, 0,
                                 0, 0, 0
                             };

static uint8_t USBD_MIC_Init(USBD_HandleTypeDef *pdev, uint8_t cfgidx);
static uint8_t USBD_MIC_DeInit(USBD_HandleTypeDef *pdev, uint8_t cfgidx);
static uint8_t USBD_MIC_Setup(USBD_HandleTypeDef * pdev, USBD_SetupReqTypedef * req);
static uint8_t USBD_MIC_EP0TxReady(USBD_HandleTypeDef * pdev);
static uint8_t USBD_MIC_EP0RxReady(USBD_HandleTypeDef * pdev);
static uint8_t USBD_MIC_DataIn(USBD_HandleTypeDef *pdev, uint8_t epnum);
static uint8_t USBD_MIC_DataOut(USBD_HandleTypeDef *pdev, uint8_t epnum);
static uint8_t USBD_MIC_SOF(USBD_HandleTypeDef * pdev);
static uint8_t USBD_MIC_IsoInIncomplete(USBD_HandleTypeDef *pdev, uint8_t epnum);
static uint8_t USBD_MIC_IsoOutIncomplete(USBD_HandleTypeDef *pdev, uint8_t epnum);
static uint8_t *USBD_MIC_GetCfgDesc(uint16_t * length);
static uint8_t *USBD_MIC_GetQualifierDesc(uint16_t * length);
static uint8_t USBD_MIC_TransmitNext(USBD_HandleTypeDef * pdev);

USBD_ClassTypeDef USBD_MIC = {
    USBD_MIC_Init,
    USBD_MIC_DeInit,
    USBD_MIC_Setup,
    USBD_MIC_EP0TxReady,
    USBD_MIC_EP0RxReady,
    USBD_MIC_DataIn,
    USBD_MIC_DataOut,
    USBD_MIC_SOF,
    USBD_MIC_IsoInIncomplete,
    USBD_MIC_IsoOutIncomplete,
    USBD_MIC_GetCfgDesc,
    USBD_MIC_GetCfgDesc,
    USBD_MIC_GetCfgDesc,
    USBD_MIC_GetQualifierDesc
};

static uint8_t USBD_MIC_Init(USBD_HandleTypeDef *pdev, uint8_t cfgidx) {
    UNUSED(cfgidx);
    mic_state.alt_setting = 0U;
    mic_state.busy = 0U;
    set_interface_requests = 0U;
    set_interface_accepted = 0U;
    requested_alt = 0U;
    tx_attempts = 0U;
    tx_queued = 0U;
    tx_errors = 0U;
    data_in_callbacks = 0U;
    iso_incomplete = 0U;
    last_tx_status = UINT32_MAX;
    UsbGate_Init();

    return USBD_OK;
}

static uint8_t USBD_MIC_DeInit(USBD_HandleTypeDef *pdev, uint8_t cfgidx) {
    UNUSED(cfgidx);
    mic_state.alt_setting = 0U;
    mic_state.busy = 0U;
    (void)USBD_LL_CloseEP(pdev, MIC_EP_IN);
    return USBD_OK;
}

static uint8_t USBD_MIC_Setup(USBD_HandleTypeDef *pdev, USBD_SetupReqTypedef *req) {
    if ((req->bmRequest & USB_REQ_TYPE_MASK) == USB_REQ_TYPE_CLASS) {
        uint8_t recipient = req->bmRequest & USB_REQ_RECIPIENT_MASK;
        uint8_t entity = (uint8_t)(req->wIndex >> 8U);
        uint8_t control = (uint8_t)(req->wValue >> 8U);

        if (recipient == USB_REQ_RECIPIENT_ENDPOINT &&
            (uint8_t)req->wIndex == MIC_EP_IN &&
            control == 1U && req->wLength == 3U) {
            if (req->bRequest == 0x81U) {
                (void)USBD_CtlSendData(pdev, (uint8_t *)mic_sample_frequency, 3U);
                return USBD_OK;
            }
            if (req->bRequest == 0x01U) {
                mic_control_target = MIC_CONTROL_FREQUENCY;
                (void)USBD_CtlPrepareRx(pdev, mic_set_frequency, 3U);
                return USBD_OK;
            }
        }

        if (recipient == USB_REQ_RECIPIENT_INTERFACE &&
            (uint8_t)req->wIndex == MIC_INTERFACE_CONTROL &&
            entity == 2U && control == 1U && req->wLength == 1U) {
            if (req->bRequest == 0x81U) {
                (void)USBD_CtlSendData(pdev, &mic_mute, 1U);
                return USBD_OK;
            }
            if (req->bRequest == 0x01U) {
                mic_control_target = MIC_CONTROL_MUTE;
                (void)USBD_CtlPrepareRx(pdev, &mic_mute, 1U);
                return USBD_OK;
            }
        }

        USBD_CtlError(pdev, req);
        return USBD_FAIL;
    }

    if ((req->bmRequest & USB_REQ_TYPE_MASK) == USB_REQ_TYPE_STANDARD &&
        (req->bmRequest & USB_REQ_RECIPIENT_MASK) == USB_REQ_RECIPIENT_INTERFACE &&
        req->wIndex == MIC_INTERFACE_STREAM) {
        if (req->bRequest == USB_REQ_GET_INTERFACE && req->wLength == 1U) {
            mic_interface_response = mic_state.alt_setting;
            (void)USBD_CtlSendData(pdev, &mic_interface_response, 1U);
            return USBD_OK;
        }

        if (req->bRequest == USB_REQ_SET_INTERFACE) {
            ++set_interface_requests;
            requested_alt = req->wValue;
            if (req->wLength != 0U || (req->wValue != 0U && req->wValue != 1U)) {
                return USBD_FAIL;
            }

            mic_state.alt_setting = (uint8_t)req->wValue;
            mic_state.busy = 0U;
            ++set_interface_accepted;
            if (mic_state.alt_setting == 1U) {
                if (USBD_LL_OpenEP(pdev, MIC_EP_IN, USBD_EP_TYPE_ISOC, 34U) != USBD_OK) {
                    ++tx_errors;
                    return USBD_FAIL;
                }
                pdev->ep_in[MIC_EP_IN & 0x0FU].is_used = 1U;
                return USBD_MIC_TransmitNext(pdev);
            }
            (void)USBD_LL_CloseEP(pdev, MIC_EP_IN);
            pdev->ep_in[MIC_EP_IN & 0x0FU].is_used = 0U;
            return USBD_OK;
        }
    }

    USBD_CtlError(pdev, req);
    return USBD_FAIL;
}

static uint8_t USBD_MIC_DataIn(USBD_HandleTypeDef *pdev, uint8_t epnum) {
    if (epnum == (MIC_EP_IN & 0x0FU) && mic_state.alt_setting == 1U) {
        ++data_in_callbacks;
        mic_state.busy = 0U;
        return USBD_MIC_TransmitNext(pdev);
    }
    return USBD_OK;
}

static uint8_t USBD_MIC_DataOut(USBD_HandleTypeDef *pdev, uint8_t epnum) {
    UNUSED(pdev);
    UNUSED(epnum);
    return USBD_OK;
}

static uint8_t USBD_MIC_SOF(USBD_HandleTypeDef *pdev) {
    UNUSED(pdev);
    return USBD_OK;
}

static uint8_t USBD_MIC_TransmitNext(USBD_HandleTypeDef *pdev) {
    if (mic_state.alt_setting != 1U || mic_state.busy != 0U) {
        return USBD_OK;
    }

    uint32_t length = UsbGate_BuildFrame(mic_packet);
    ++tx_attempts;
    uint8_t status = USBD_LL_Transmit(pdev, MIC_EP_IN, mic_packet, length);
    last_tx_status = status;
    if (status != USBD_OK) {
        ++tx_errors;
        return USBD_FAIL;
    }
    ++tx_queued;
    mic_state.busy = 1U;
    return USBD_OK;
}

static uint8_t USBD_MIC_IsoInIncomplete(USBD_HandleTypeDef *pdev, uint8_t epnum) {
    if (epnum == (MIC_EP_IN & 0x0FU)) {
        ++iso_incomplete;
        mic_state.busy = 0U;
        if (mic_state.alt_setting == 1U) {
            return USBD_MIC_TransmitNext(pdev);
        }
    }
    return USBD_OK;
}

static uint8_t USBD_MIC_IsoOutIncomplete(USBD_HandleTypeDef *pdev, uint8_t epnum) {
    UNUSED(pdev);
    UNUSED(epnum);
    return USBD_OK;
}

static uint8_t USBD_MIC_EP0TxReady(USBD_HandleTypeDef *pdev) {
    UNUSED(pdev);
    return USBD_OK;
}

static uint8_t USBD_MIC_EP0RxReady(USBD_HandleTypeDef *pdev) {
    if (mic_control_target == MIC_CONTROL_FREQUENCY) {
        if (mic_set_frequency[0] != 0x80U ||
            mic_set_frequency[1] != 0x3EU ||
            mic_set_frequency[2] != 0x00U) {
            mic_control_target = MIC_CONTROL_NONE;
            USBD_CtlError(pdev, &pdev->request);
            return USBD_FAIL;
        }
    }
    else if (mic_control_target == MIC_CONTROL_MUTE) {
        if (mic_mute > 1U) {
            mic_control_target = MIC_CONTROL_NONE;
            USBD_CtlError(pdev, &pdev->request);
            return USBD_FAIL;
        }
    }
    else {
        return USBD_OK;
    }

    mic_control_target = MIC_CONTROL_NONE;
    (void)USBD_CtlSendStatus(pdev);
    return USBD_OK;
}

static uint8_t *USBD_MIC_GetCfgDesc(uint16_t *length) {
    *length = (uint16_t)sizeof(mic_config_descriptor);
    return mic_config_descriptor;
}

static uint8_t *USBD_MIC_GetQualifierDesc(uint16_t *length) {
    *length = sizeof(mic_qualifier_descriptor);
    return mic_qualifier_descriptor;
}

void UsbMic_GetStats(USB_MicStatsTypeDef *stats) {
    if (stats == NULL) {
        return;
    }

    stats->alt_setting = mic_state.alt_setting;
    stats->set_interface_requests = set_interface_requests;
    stats->set_interface_accepted = set_interface_accepted;
    stats->requested_alt = requested_alt;
    stats->tx_attempts = tx_attempts;
    stats->tx_queued = tx_queued;
    stats->tx_errors = tx_errors;
    stats->data_in_callbacks = data_in_callbacks;
    stats->iso_incomplete = iso_incomplete;
    stats->last_tx_status = last_tx_status;
}
