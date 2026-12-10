#pragma once
#include "hb_types.h"
#include "hb_claims.h"

typedef struct {
    char board[24];
    char profile[20];
    char device_id[20];
    bool host_build;
    uint8_t battery_pct;
    bool charging;
    float cpu_temp_c;
    uint8_t ram_pct;        // internal RAM used: the one that kills the device
    uint32_t ram_free_kb, psram_free_kb, psram_total_kb;
    uint8_t storage_pct;
    bool wifi_up, bt_up, sd_ok, radio_present;
    uint8_t notifications;
    uint32_t uptime_s;
    /* Where each figure came from. The UI draws these, so a value the HAL could
     * not read shows as -- instead of as a default that looks measured. */
    hb_stat_src_t battery_src, temp_src, ram_src, storage_src;
    /* hb_input_kind_t as a plain byte: the UI needs the control surface to word
     * its own hints, and this header should not pull the board model in. */
    uint8_t input_kind;
    /* The clock is only as good as its source, so the source travels with it.
     * heap_low_kb is the lowest free internal RAM since boot: a high-water mark
     * that catches a leak the instantaneous figure hides. */
    bool clock_set;
    char clock_src[16];
    uint32_t heap_low_kb;
} hb_sys_state_t;

/* A value that is constant for one boot and different at the next. Not an identity: two
 * boots can draw the same number, so it only separates records written in different runs. */
uint32_t hb_boot_id(void);

void hb_sys_init(void);
void hb_sys_tick(void);
/* Q598 closed: read every figure again now, past the 1 Hz throttle, without touching the clock. The harness calls this in
 * each scene's child process, after the scene's knob is in the environment, so a frame is a frame of the state the
 * scene names rather than the state the parent happened to read. */
void hb_sys_reread(void);

/* Sleep, in milliseconds. The platform owns this call so that no source outside the platform has to
 * include an RTOS header to wait: the warn gate compiles each source on its own, and the host FreeRTOS
 * stub declares no vTaskDelay, so hb_console.c failed that gate on a declaration the device build got
 * for free from a header it happened to include. One owner, one place to change it. */
void hb_sys_delay_ms(uint32_t ms);
const hb_sys_state_t *hb_sys_state(void);
const char *hb_sys_time_str(void);   // HH:MM, from the RTC/system clock
const char *hb_sys_date_str(void);   // YYMMDD, or "--" when the clock cannot be defended (a closed finding)
const char *hb_sys_date_of_str(int64_t unix_ts);  // a stored moment as a day, or "--" when there is no moment
