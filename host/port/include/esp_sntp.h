#pragma once
#define ESP_SNTP_OPMODE_POLL          0
#define SNTP_SYNC_STATUS_RESET        0
#define SNTP_SYNC_STATUS_COMPLETED    2
void esp_sntp_setoperatingmode(int mode);
void esp_sntp_setservername(int idx, const char *name);
void esp_sntp_init(void);
int  sntp_get_sync_status(void);
/* The seam a suite needs: the device learns this from the network, a test sets it. */
void qshim_set_sync_status(int status);
