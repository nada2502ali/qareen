#include "hb_time.h"
#include <string.h>
#include <time.h>
#include "esp_sntp.h"
#include "hb_log.h"

static hb_clock_t s_clock = HB_CLOCK_UNSET;
static bool s_started;

void hb_time_init(void)
{
    // Monotonic from the first millisecond: uptime is known, the date is not.
    s_clock = HB_CLOCK_MONOTONIC;
    s_started = false;
}

void hb_time_poll(bool net_up)
{
    if (s_clock == HB_CLOCK_SNTP) return;
    if (!net_up) return;
    if (!s_started) {
        esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "pool.ntp.org");
        esp_sntp_init();
        s_started = true;
        HB_LOGI("time", "sntp started; the clock stays monotonic until it syncs");
        return;
    }
    if (sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
        s_clock = HB_CLOCK_SNTP;
        HB_LOGI("time", "sntp synced");
    }
}

hb_clock_t hb_time_clock(void) { return s_clock; }

const char *hb_time_source_str(void)
{
    switch (s_clock) {
    case HB_CLOCK_SNTP: return "sntp";
    case HB_CLOCK_MONOTONIC: return "monotonic-only";
    default: return "unset";
    }
}

int64_t hb_time_unix(void)
{
    if (s_clock != HB_CLOCK_SNTP) return -1;
    return (int64_t)time(NULL);
}
