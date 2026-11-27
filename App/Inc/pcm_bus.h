#ifndef PCM_BUS_H
#define PCM_BUS_H

#include <stdint.h>

#define PCM_CONSUMER_USB 0U
#define PCM_CONSUMER_DSP 1U
#define PCM_CONSUMER_COUNT 2U

void PcmBus_Init(void);
void PcmBus_Publish(const int16_t *src, uint32_t count);
uint32_t PcmBus_Subscribe(void);
uint32_t PcmBus_Read(uint32_t consumer, int16_t *dst, uint32_t count);
uint32_t PcmBus_GetAvailable(uint32_t consumer);
uint64_t PcmBus_GetWritePosition(void);
uint32_t PcmBus_GetPublishedCount(void);

#endif /* PCM_BUS_H */
