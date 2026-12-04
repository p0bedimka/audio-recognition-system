#include "pcm_bus.h"
#include "app_config.h"
#include <stddef.h>

/* PCM-ring расположен в DTCM и не использует динамические буферы. */
__attribute__ ((section
(
".dtcm_bss"
)
,
aligned (
4
)
)
)
static int16_t pcm_ring[APP_PCM_RING_SAMPLES];

static uint64_t pcm_write_position;
static volatile uint32_t pcm_published_samples;
static uint64_t consumer_positions[PCM_CONSUMER_COUNT];
static uint32_t subscribed_consumers;

void PcmBus_Init(void) {
    pcm_write_position = 0U;
    pcm_published_samples = 0U;
    subscribed_consumers = 0U;
    for (uint32_t i = 0U; i < PCM_CONSUMER_COUNT; ++i) {
        consumer_positions[i] = 0U;
    }
}

uint32_t PcmBus_Subscribe(void) {
    if (subscribed_consumers >= PCM_CONSUMER_COUNT) {
        return PCM_CONSUMER_COUNT;
    }

    uint32_t slot = subscribed_consumers++;
    consumer_positions[slot] = pcm_write_position;
    return slot;
}

/* Публикует блок и возвращает количество записанных сэмплов. */
void PcmBus_Publish(const int16_t *src, uint32_t count) {
    for (uint32_t i = 0U; i < count; ++i) {
        uint32_t index = (uint32_t)(pcm_write_position % APP_PCM_RING_SAMPLES);
        pcm_ring[index] = src[i];
        ++pcm_write_position;
    }
    pcm_published_samples += count;
}

uint32_t PcmBus_Read(uint32_t consumer, int16_t *dst, uint32_t count) {
    if (consumer >= PCM_CONSUMER_COUNT || dst == NULL) {
        return 0U;
    }

    uint64_t available = pcm_write_position - consumer_positions[consumer];
    if (available > APP_PCM_RING_SAMPLES) {
        consumer_positions[consumer] = pcm_write_position - APP_PCM_RING_SAMPLES;
    }

    uint32_t actual = count;
    if ((uint64_t)actual > pcm_write_position - consumer_positions[consumer]) {
        actual = (uint32_t)(pcm_write_position - consumer_positions[consumer]);
    }

    for (uint32_t i = 0U; i < actual; ++i) {
        uint32_t index = consumer_positions[consumer] % APP_PCM_RING_SAMPLES;
        dst[i] = pcm_ring[index];
        ++consumer_positions[consumer];
    }
    return actual;
}

uint32_t PcmBus_GetAvailable(uint32_t consumer) {
    if (consumer >= PCM_CONSUMER_COUNT) {
        return 0U;
    }

    uint64_t available = pcm_write_position - consumer_positions[consumer];
    if (available > APP_PCM_RING_SAMPLES) {
        consumer_positions[consumer] = pcm_write_position - APP_PCM_RING_SAMPLES;
        available = APP_PCM_RING_SAMPLES;
    }
    return (uint32_t)available;
}

uint64_t PcmBus_GetWritePosition(void) {
    return pcm_write_position;
}

uint32_t PcmBus_GetPublishedCount(void) {
    return pcm_published_samples;
}
