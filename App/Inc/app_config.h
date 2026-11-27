#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>

#ifndef APP_ENABLE_BUTTON
#define APP_ENABLE_BUTTON          0
#endif
#ifndef APP_ENABLE_LOG
#define APP_ENABLE_LOG             1
#endif

/* Единый источник параметров прикладной прошивки. */
#define APP_AUDIO_FREQ_HZ          16000U
#define APP_DMA_BLOCK_SAMPLES      80U
#define APP_DMA_BLOCK_WORDS        160U
#define APP_PCM_RING_SAMPLES       16000U
#define APP_USB_FRAME_SAMPLES      16U
#define APP_USB_FRAME_BYTES        32U
#define APP_USB_MAX_FRAME_BYTES    34U
#define APP_USB_MAX_FRAME_SAMPLES  (APP_USB_MAX_FRAME_BYTES / 2U)
#define APP_USB_ELASTIC_SAMPLES    128U
#define APP_USB_ELASTIC_TARGET     64U
#define APP_USB_SLIP_LOW           32U
#define APP_USB_SLIP_HIGH          96U
#define APP_BTN_DEBOUNCE_MS        25U
#define APP_FADE_MS                5U
#define APP_LOG_BAUD               1000000U
#define APP_LOG_RING_SIZE          8192U
#define APP_USB_TASK_PERIOD_MS     1U

#endif /* APP_CONFIG_H */
