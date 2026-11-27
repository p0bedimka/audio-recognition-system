#ifndef AUDIO_IF_H
#define AUDIO_IF_H

#include <stdint.h>
#include "cmsis_os2.h"
#include "stm32h7xx_hal.h"

void AudioIf_Init(void);
HAL_StatusTypeDef AudioIf_Start(void);
uint32_t AudioIf_GetStartStatus(void);
uint32_t AudioIf_GetBlockCount(void);
uint32_t AudioIf_GetOverrunCount(void);
int32_t *AudioIf_GetBuffer(void);
osStatus_t AudioIf_GetBlock(uint8_t * half);

#endif /* AUDIO_IF_H */
