#include "ctrl.h"
#include "app_config.h"
#if APP_ENABLE_BUTTON
#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"

extern void UsbGate_SetOpen(uint32_t open);

static osMessageQueueId_t button_queue;
static StaticQueue_t button_queue_control;
static uint8_t button_queue_storage[8U * sizeof(uint32_t)] __attribute__((aligned(4)));
static uint32_t press_count;
static uint32_t gate_open;

void Ctrl_Init(void) {
    button_queue = osMessageQueueNew(8U, sizeof(uint32_t),
                                     &(const osMessageQueueAttr_t){
                                         .cb_mem  = &button_queue_control,
                                         .cb_size = sizeof(button_queue_control),
                                         .mq_mem  = button_queue_storage,
                                         .mq_size = sizeof(button_queue_storage)
                                     });
    if (button_queue == NULL) {
        Error_Handler();
    }
}

void Ctrl_EnableExti(void) {
    HAL_NVIC_SetPriority(EXTI15_10_IRQn, 6U, 0U);
    HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

void StartCtrlTask(void *argument) {
    (void)argument;
    Ctrl_EnableExti();

    for (;;) {
        uint32_t raw_time = 0U;
        if (osMessageQueueGet(button_queue, &raw_time, NULL, osWaitForever) == osOK) {
            osDelay(APP_BTN_DEBOUNCE_MS);

            /* Кнопка установлена как активная низким уровнем. */
            uint32_t level = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13);
            if (level == GPIO_PIN_RESET) {
                if (!gate_open) {
                    ++press_count;
                    gate_open = 1U;
                    UsbGate_SetOpen(1U);
                    HAL_GPIO_WritePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin, GPIO_PIN_SET);
                }
            }
            else if (gate_open) {
                gate_open = 0U;
                UsbGate_SetOpen(0U);
                HAL_GPIO_WritePin(LED_BLUE_GPIO_Port, LED_BLUE_Pin, GPIO_PIN_RESET);
            }
        }
    }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    if (GPIO_Pin == GPIO_PIN_13 && button_queue != NULL) {
        uint32_t tick = HAL_GetTick();
        (void)osMessageQueuePut(button_queue, &tick, 0U, 0U);
    }
}

uint32_t Ctrl_GetOpenCount(void) {
    return gate_open;
}

uint32_t Ctrl_GetPressCount(void) {
    return press_count;
}
#endif
