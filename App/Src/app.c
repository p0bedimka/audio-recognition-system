//
// Created by Pobed on 26.11.2026.
//
#include "app.h"
#include "display.h"
#include "audio_if.h"
#include "audio_task.h"
#include "pcm_bus.h"
#include "app_config.h"
#if APP_ENABLE_LOG
#include "log.h"
#endif
#if APP_ENABLE_BUTTON
#include "ctrl.h"
#endif
#include "main.h"
#include "FreeRTOS.h"
#include "cmsis_os2.h"
#include "usb_device.h"

static osThreadId_t audioTaskHandle;
static StaticTask_t audioTaskControl;
static uint32_t audioTaskStack[1024U];
static const osThreadAttr_t audioTaskAttributes = {
    .name       = "AudioTask",
    .cb_mem     = &audioTaskControl,
    .cb_size    = sizeof(audioTaskControl),
    .stack_mem  = audioTaskStack,
    .stack_size = sizeof(audioTaskStack),
    .priority   = osPriorityAboveNormal,
};

#if APP_ENABLE_BUTTON
static osThreadId_t ctrlTaskHandle;
static StaticTask_t ctrlTaskControl;
static uint32_t ctrlTaskStack[512U];
static const osThreadAttr_t ctrlTaskAttributes = {
    .name       = "CtrlTask",
    .cb_mem     = &ctrlTaskControl,
    .cb_size    = sizeof(ctrlTaskControl),
    .stack_mem  = ctrlTaskStack,
    .stack_size = sizeof(ctrlTaskStack),
    .priority   = osPriorityNormal,
};
#endif

#if APP_ENABLE_LOG
static osThreadId_t logTaskHandle;
static StaticTask_t logTaskControl;
static uint32_t logTaskStack[512U];
static const osThreadAttr_t logTaskAttributes = {
    .name       = "LogTask",
    .cb_mem     = &logTaskControl,
    .cb_size    = sizeof(logTaskControl),
    .stack_mem  = logTaskStack,
    .stack_size = sizeof(logTaskStack),
    .priority   = osPriorityBelowNormal,
};
#endif

void App_Init(void) {
    if (Display_ShowLogo() != 0) {
        Error_Handler();
    }
    PcmBus_Init();
    AudioIf_Init();
#if APP_ENABLE_LOG
    Log_Init();
#endif
#if APP_ENABLE_BUTTON
    Ctrl_Init();
#endif
}

void App_Run(void) {
    audioTaskHandle = osThreadNew(StartAudioTask, NULL, &audioTaskAttributes);
#if APP_ENABLE_BUTTON
    ctrlTaskHandle = osThreadNew(StartCtrlTask, NULL, &ctrlTaskAttributes);
#endif
#if APP_ENABLE_LOG
    logTaskHandle = osThreadNew(StartLogTask, NULL, &logTaskAttributes);
#endif

    if (audioTaskHandle == NULL
#if APP_ENABLE_BUTTON
        || ctrlTaskHandle == NULL
#endif
#if APP_ENABLE_LOG
        || logTaskHandle == NULL
#endif
    ) {
        Error_Handler();
    }

    MX_USB_DEVICE_Init();
}
