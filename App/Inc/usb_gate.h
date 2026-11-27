#ifndef USB_GATE_H
#define USB_GATE_H

#include <stdint.h>

void UsbGate_Init(void);
void UsbGate_SetOpen(uint32_t open);
uint32_t UsbGate_IsOpen(void);
uint32_t UsbGate_BuildFrame(uint8_t * dst);
void UsbGate_GetStats(uint32_t * up, uint32_t * down,
                      uint32_t * under, uint32_t * over,
                      uint32_t * level);

#endif
