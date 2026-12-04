#include "usb_gate.h"
#include "app_config.h"
#include "pcm_bus.h"
#include "cmsis_os2.h"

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
static volatile uint32_t gate_open;
static volatile uint32_t gate_target_gain;
static uint32_t elastic_level = APP_USB_ELASTIC_TARGET;
static uint32_t slip_up;
static uint32_t slip_down;
static uint32_t underrun;
static uint32_t overrun;
static volatile uint32_t fade_remaining;
static volatile uint32_t fade_gain;
static uint32_t primed;

void UsbGate_Init(void) {
    consumer = PcmBus_Subscribe();
#if APP_ENABLE_BUTTON
    gate_open = 0U;
    gate_target_gain = 0U;
    fade_gain = 0U;
#else
    gate_open = 1U;
    gate_target_gain = 100U;
    fade_gain = 100U;
#endif
    elastic_level = APP_USB_ELASTIC_TARGET;
    fade_remaining = 0U;
    primed = 0U;
}

void UsbGate_SetOpen(uint32_t open) {
    gate_open = (open != 0U) ? 1U : 0U;
    gate_target_gain = gate_open ? 100U : 0U;
    fade_remaining = APP_AUDIO_FREQ_HZ * APP_FADE_MS / 1000U;
}

uint32_t UsbGate_IsOpen(void) {
    return gate_open;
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

        if (fade_remaining > 0U) {
            int32_t difference = (int32_t)gate_target_gain - (int32_t)fade_gain;
            fade_gain = (uint32_t)((int32_t)fade_gain +
                                   difference / (int32_t)fade_remaining);
            --fade_remaining;
        }
        else {
            fade_gain = gate_target_gain;
        }

        sample = (sample * (int32_t)fade_gain) / 100;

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
