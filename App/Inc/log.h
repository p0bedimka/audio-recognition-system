#ifndef APP_LOG_H
#define APP_LOG_H

#include <stdint.h>

void Log_Init(void);
void Log_Write(const char *text);
uint32_t Log_GetDroppedCount(void);
void StartLogTask(void *argument);

#endif
