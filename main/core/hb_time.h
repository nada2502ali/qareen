#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// The device has no battery-backed clock. A boot-time RTC re-init and the FAT
// timestamp field are both known to produce wrong times, so nothing here pretends
// to know the date until the network has told it. Until then the clock is
// monotonic and every artifact says so.
typedef enum { HB_CLOCK_UNSET = 0, HB_CLOCK_MONOTONIC, HB_CLOCK_SNTP } hb_clock_t;

void hb_time_init(void);
void hb_time_poll(bool net_up);        // starts SNTP once the network is up
hb_clock_t hb_time_clock(void);
const char *hb_time_source_str(void);  // "sntp", "monotonic-only" or "unset"
int64_t hb_time_unix(void);            // -1 unless the clock is disciplined
