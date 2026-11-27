#ifndef APP_CTRL_H
#define APP_CTRL_H

#include <stdint.h>

void Ctrl_Init(void);
void Ctrl_EnableExti(void);
void StartCtrlTask(void *argument);
uint32_t Ctrl_GetOpenCount(void);
uint32_t Ctrl_GetPressCount(void);

#endif
