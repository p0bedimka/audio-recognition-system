#include "app_config.h"
#if APP_ENABLE_LOG
#include "log.h"
#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"
#include "semphr.h"
#include "audio_if.h"
#include "pcm_bus.h"
#include "usb_gate.h"
#include "usb_mic.h"
#include "string.h"

extern UART_HandleTypeDef huart2;

/* Лог-ring находится в D2 и передаётся DMA USART2. */
__attribute__ ((section(".dma_d2"), aligned (32)))
static uint8_t log_ring[APP_LOG_RING_SIZE];

static StaticSemaphore_t log_mutex_control;
static SemaphoreHandle_t log_mutex;
static volatile uint32_t log_head;
static volatile uint32_t log_tail;
static volatile uint32_t log_dropped;
static volatile uint32_t dma_length;
static volatile uint32_t dma_tail;
static volatile uint32_t dma_busy;
static volatile uint32_t uart_tx_errors;

static void Log_AppendText(char *buffer, uint32_t *position, const char *text) {
    while (*text != '\0') {
        buffer[(*position)++] = *text++;
    }
}

static void Log_AppendNumber(char *buffer, uint32_t *position, uint32_t value) {
    char digits[10];
    uint32_t count = 0U;

    do {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    }
    while (value != 0U);

    while (count > 0U) {
        buffer[(*position)++] = digits[--count];
    }
}

static void Log_AppendField(char *buffer, uint32_t *position,
                            const char *name, uint32_t value) {
    Log_AppendText(buffer, position, name);
    Log_AppendNumber(buffer, position, value);
    Log_AppendText(buffer, position, " ");
}

static void Log_WriteDiagnostics(void) {
    static uint32_t previous_blocks;
    static uint32_t previous_samples;
    static uint32_t previous_tx;
    static uint32_t previous_in;
    char line[448];
    uint32_t position = 0U;
    uint32_t blocks = AudioIf_GetBlockCount();
    uint32_t samples = PcmBus_GetPublishedCount();
    uint32_t up = 0U;
    uint32_t down = 0U;
    uint32_t underrun = 0U;
    uint32_t overrun = 0U;
    uint32_t level = 0U;
    USB_MicStatsTypeDef usb;

    UsbGate_GetStats(&up, &down, &underrun, &overrun, &level);
    UsbMic_GetStats(&usb);

    Log_AppendText(line, &position, "DIAG ");
    Log_AppendField(line, &position, "start=", AudioIf_GetStartStatus());
    Log_AppendField(line, &position, "blocks=", blocks);
    Log_AppendField(line, &position, "dblocks=", blocks - previous_blocks);
    Log_AppendField(line, &position, "dma_ovr=", AudioIf_GetOverrunCount());
    Log_AppendField(line, &position, "pcm=", samples);
    Log_AppendField(line, &position, "dpcm=", samples - previous_samples);
    Log_AppendField(line, &position, "alt=", usb.alt_setting);
    Log_AppendField(line, &position, "setif=", usb.set_interface_requests);
    Log_AppendField(line, &position, "setok=", usb.set_interface_accepted);
    Log_AppendField(line, &position, "reqalt=", usb.requested_alt);
    Log_AppendField(line, &position, "try=", usb.tx_attempts);
    Log_AppendField(line, &position, "tx=", usb.tx_queued);
    Log_AppendField(line, &position, "dtx=", usb.tx_queued - previous_tx);
    Log_AppendField(line, &position, "txerr=", usb.tx_errors);
    Log_AppendField(line, &position, "txstat=", usb.last_tx_status);
    Log_AppendField(line, &position, "in=", usb.data_in_callbacks);
    Log_AppendField(line, &position, "din=", usb.data_in_callbacks - previous_in);
    Log_AppendField(line, &position, "isomiss=", usb.iso_incomplete);
    Log_AppendField(line, &position, "under=", underrun);
    Log_AppendField(line, &position, "over=", overrun);
    Log_AppendField(line, &position, "slip+=", up);
    Log_AppendField(line, &position, "slip-=", down);
    Log_AppendField(line, &position, "level=", level);
    Log_AppendField(line, &position, "uart_err=", uart_tx_errors);
    Log_AppendField(line, &position, "log_drop=", Log_GetDroppedCount());
    Log_AppendText(line, &position, "\r\n");
    line[position] = '\0';
    Log_Write(line);

    previous_blocks = blocks;
    previous_samples = samples;
    previous_tx = usb.tx_queued;
    previous_in = usb.data_in_callbacks;
}

void Log_Init(void) {
    log_mutex = xSemaphoreCreateMutexStatic(&log_mutex_control);
    if (log_mutex == NULL) {
        Error_Handler();
    }
    log_head = 0U;
    log_tail = 0U;
    log_dropped = 0U;
    dma_busy = 0U;
    dma_tail = 0U;
    dma_length = 0U;
    uart_tx_errors = 0U;
    Log_Write("BOOT: UART diagnostics enabled\r\n");
}

void StartLogTask(void *argument) {
    (void)argument;
    uint32_t diagnostic_ticks = 0U;
    for (;;) {
        if (dma_busy == 0U && log_tail != log_head) {
            uint32_t length = 0U;
            if (log_head > log_tail) {
                length = log_head - log_tail;
            }
            else {
                length = APP_LOG_RING_SIZE - log_tail;
            }

            if (length > 0U) {
                dma_tail = log_tail;
                dma_length = length;
                dma_busy = 1U;
                if (HAL_UART_Transmit_DMA(&huart2, &log_ring[log_tail], length) != HAL_OK) {
                    dma_busy = 0U;
                    dma_length = 0U;
                    ++uart_tx_errors;
                }
            }
        }

        if (++diagnostic_ticks >= 1000U) {
            diagnostic_ticks = 0U;
            Log_WriteDiagnostics();
        }
        osDelay(1U);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if (huart == &huart2) {
        ++uart_tx_errors;
        dma_busy = 0U;
        dma_length = 0U;
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if (huart == &huart2 && dma_busy != 0U) {
        log_tail = (dma_tail + dma_length) % APP_LOG_RING_SIZE;
        dma_busy = 0U;
        dma_length = 0U;
    }
}

void Log_Write(const char *text) {
    if (text == NULL || log_mutex == NULL) {
        return;
    }

    if (xSemaphoreTake(log_mutex, 0U) != pdTRUE) {
        ++log_dropped;
        return;
    }

    for (const char *p = text; *p != '\0'; ++p) {
        uint32_t next = (log_head + 1U) % APP_LOG_RING_SIZE;
        if (next == log_tail) {
            ++log_dropped;
            break;
        }
        log_ring[log_head] = (uint8_t) * p;
        log_head = next;
    }

    xSemaphoreGive(log_mutex);
}

uint32_t Log_GetDroppedCount(void) {
    return log_dropped;
}
#endif
