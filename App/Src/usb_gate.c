#include "usb_gate.h"
#include "app_config.h"
#include "pcm_bus.h"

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
static int16_t gate_samples[APP_USB_MAX_FRAME_SAMPLES];

static uint32_t consumer;
static uint32_t elastic_level = APP_USB_ELASTIC_TARGET;
static uint32_t slip_up;
static uint32_t slip_down;
static uint32_t underrun;
static uint32_t overrun;
static uint32_t primed;

void UsbGate_Init(void) {
    consumer = PcmBus_Subscribe();
    elastic_level = APP_USB_ELASTIC_TARGET;
    primed = 0U;
}

uint32_t UsbGate_BuildFrame(uint8_t *dst) {
    uint32_t available = PcmBus_GetAvailable(consumer);

    if (primed == 0U) {
        if (available < APP_USB_ELASTIC_TARGET) {
            for (uint32_t i = 0U; i < APP_USB_FRAME_BYTES; ++i) {
                dst[i] = 0U;
            }
            return APP_USB_FRAME_BYTES;
        }
        primed = 1U;
    }

    uint32_t count = APP_USB_FRAME_SAMPLES;

    if (available > APP_USB_SLIP_HIGH) {
        count = APP_USB_MAX_FRAME_SAMPLES;
        ++slip_up;
    }
    else if (available < APP_USB_SLIP_LOW) {
        count = 15U;
        ++slip_down;
    }

    uint32_t got = PcmBus_Read(consumer, gate_samples, count);
    if (got < count) {
        ++underrun;
        for (uint32_t i = got; i < count; ++i) {
            gate_samples[i] = 0;
        }
    }
    elastic_level = PcmBus_GetAvailable(consumer);
    if (elastic_level > APP_USB_ELASTIC_SAMPLES) {
        ++overrun;
    }

    for (uint32_t i = 0U; i < count; ++i) {
        int32_t sample = gate_samples[i];

        dst[2U * i] = (uint8_t)((uint16_t)sample & 0xFFU);
        dst[2U * i + 1U] = (uint8_t)(((uint16_t)sample >> 8U) & 0xFFU);
    }

    for (uint32_t i = count; i < APP_USB_MAX_FRAME_SAMPLES; ++i) {
        dst[2U * i] = 0U;
        dst[2U * i + 1U] = 0U;
    }

    return count * 2U;
}

void UsbGate_GetStats(uint32_t *up, uint32_t *down,
                      uint32_t *under, uint32_t *over,
                      uint32_t *level) {
    if (up) *up = slip_up;
    if (down) *down = slip_down;
    if (under) *under = underrun;
    if (over) *over = overrun;
    if (level) *level = elastic_level;
}
