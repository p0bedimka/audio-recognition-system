#include "audio_if.h"
#include "app_config.h"
#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"
#include "stm32h7xx_hal.h"
#include "queue.h"

extern DFSDM_Filter_HandleTypeDef hdfsdm1_filter0;
extern DMA_HandleTypeDef hdma_dfsdm1_flt0;

__attribute__ ((section
(
".dma_d2"
)
,
aligned (
32
)
)
)
static int32_t dfsdm_buffer[APP_DMA_BLOCK_WORDS];

static osMessageQueueId_t block_queue;
static StaticQueue_t block_queue_control;
static uint8_t block_queue_storage[4U * sizeof(uint8_t)] __attribute__((aligned(4)));
static volatile uint32_t block_count;
static volatile uint32_t overrun_count;
static volatile uint32_t start_status = UINT32_MAX;

void AudioIf_Init(void) {
    block_queue = osMessageQueueNew(4U, sizeof(uint8_t),
                                    &(const osMessageQueueAttr_t){
                                        .cb_mem  = &block_queue_control,
                                        .cb_size = sizeof(block_queue_control),
                                        .mq_mem  = block_queue_storage,
                                        .mq_size = sizeof(block_queue_storage)
                                    });
    if (block_queue == NULL) {
        Error_Handler();
    }
    block_count = 0U;
    overrun_count = 0U;
    start_status = UINT32_MAX;
}

HAL_StatusTypeDef AudioIf_Start(void) {
    HAL_StatusTypeDef status = HAL_DFSDM_FilterRegularStart_DMA(&hdfsdm1_filter0,
                                                                dfsdm_buffer,
                                                                APP_DMA_BLOCK_WORDS);
    start_status = (uint32_t)status;
    return status;
}

uint32_t AudioIf_GetStartStatus(void) {
    return start_status;
}

int32_t *AudioIf_GetBuffer(void) {
    return dfsdm_buffer;
}

uint32_t AudioIf_GetBlockCount(void) {
    return block_count;
}

uint32_t AudioIf_GetOverrunCount(void) {
    return overrun_count;
}

/* Колбэк вызывается из DMA IRQ и только неблокирующе ставит индекс половины. */
void HAL_DFSDM_FilterRegConvHalfCpltCallback(DFSDM_Filter_HandleTypeDef *hdfsdm) {
    if (hdfsdm == &hdfsdm1_filter0) {
        uint8_t half = 0U;
        ++block_count;
        if (osMessageQueuePut(block_queue, &half, 0U, 0U) != osOK) {
            ++overrun_count;
        }
    }
}

void HAL_DFSDM_FilterRegConvCpltCallback(DFSDM_Filter_HandleTypeDef *hdfsdm) {
    if (hdfsdm == &hdfsdm1_filter0) {
        uint8_t full = 1U;
        ++block_count;
        if (osMessageQueuePut(block_queue, &full, 0U, 0U) != osOK) {
            ++overrun_count;
        }
    }
}

osStatus_t AudioIf_GetBlock(uint8_t *half) {
    return osMessageQueueGet(block_queue, half, NULL, osWaitForever);
}
