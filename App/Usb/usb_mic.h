#ifndef USB_MIC_H
#define USB_MIC_H

#include "usbd_def.h"

typedef struct {
    uint32_t alt_setting;
    uint32_t set_interface_requests;
    uint32_t set_interface_accepted;
    uint32_t requested_alt;
    uint32_t tx_attempts;
    uint32_t tx_queued;
    uint32_t tx_errors;
    uint32_t data_in_callbacks;
    uint32_t iso_incomplete;
    uint32_t last_tx_status;
} USB_MicStatsTypeDef;

extern USBD_ClassTypeDef USBD_MIC;
void UsbMic_GetStats(USB_MicStatsTypeDef *stats);

#endif
