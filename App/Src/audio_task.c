#include "audio_task.h"
#include "app_config.h"
#include "audio_if.h"
#include "pcm_bus.h"
#if APP_ENABLE_LOG
#include "log.h"
#endif
#include "main.h"
#include "cmsis_os2.h"

static int16_t pcm_output[APP_DMA_BLOCK_SAMPLES];

void StartAudioTask(void *argument) {
    (void)argument;
    if (AudioIf_Start() != HAL_OK) {
#if APP_ENABLE_LOG
        Log_Write("ERROR: DFSDM DMA start failed\r\n");
#endif
        for (;;) {
            osDelay(1000U);
        }
    }

    for (;;) {
        uint8_t half = 0U;
        if (AudioIf_GetBlock(&half) == osOK) {
            int32_t *samples = AudioIf_GetBuffer();
            uint32_t offset = (half == 0U) ? 0U : APP_DMA_BLOCK_SAMPLES;

            for (uint32_t i = 0U; i < APP_DMA_BLOCK_SAMPLES; ++i) {
                int32_t value = samples[offset + i] >> 8;
                if (value > 32767) {
                    pcm_output[i] = 32767;
                }
                else if (value < -32768) {
                    pcm_output[i] = -32768;
                }
                else {
                    pcm_output[i] = (int16_t)value;
                }
            }
            PcmBus_Publish(pcm_output, APP_DMA_BLOCK_SAMPLES);
        }
    }
}
