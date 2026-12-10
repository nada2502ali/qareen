#include "hb_sys.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "hb_hal.h"
#include "hb_board_profile.h"
#include "hb_time.h"
#include "hb_log.h"
#ifndef HB_HOST_BUILD
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

void hb_sys_delay_ms(uint32_t ms)
{
#ifdef HB_HOST_BUILD
    /* The harness drives frames by hand; a real sleep would only make the suites slower. */
    (void)ms;
#else
    vTaskDelay(pdMS_TO_TICKS(ms));
#endif
}

static hb_sys_state_t s_st;
static uint64_t s_last;

void hb_sys_init(void)
{
    memset(&s_st, 0, sizeof(s_st));
    const hb_board_t *b = hb_hal_board();
    snprintf(s_st.board, sizeof(s_st.board), "%s", b->name);
    snprintf(s_st.profile, sizeof(s_st.profile), "%s", b->profile);
    snprintf(s_st.device_id, sizeof(s_st.device_id), "%s", b->device_id);
    s_st.host_build = hb_hal_is_host();
    const hb_board_profile_t *prof = hb_profile_active();
    s_st.input_kind = prof ? (uint8_t)prof->input : (uint8_t)HB_INPUT_NONE;
    s_st.battery_pct = 100;
    /* Nothing has been read yet: every figure starts with no source, so the
     * first frame shows -- rather than a default dressed as a measurement. */
    s_st.battery_src = HB_SRC_UNAVAILABLE;
    s_st.temp_src = HB_SRC_UNAVAILABLE;
    s_st.ram_src = HB_SRC_UNAVAILABLE;
    s_st.storage_src = HB_SRC_UNAVAILABLE;
    s_st.wifi_up = hb_hal_wifi_state() != HB_CAP_UNAVAILABLE;
    s_st.bt_up = hb_hal_ble_present();
    s_st.radio_present = hb_hal_subghz_present() || hb_hal_nfc_present() || hb_hal_ir_present();
    s_st.sd_ok = hb_hal_storage_mounted();
    hb_time_init();
    hb_sys_tick();
}

/* Q598 closed: the harness reads the device once, in the parent process, and forks a child per scene. The child sets the
 * scene's knob after that read, and its only refresh is hb_sys_tick(), which returns inside its 1 Hz throttle - so a
 * frame could be a frame of the state the parent read rather than the state the scene names. 07-settings-nostorage
 * drew the strip's FAT tag while the record said storage absent, which is what the sweep's T12 rule caught.
 *
 * This is that re-read under its own name: forget the throttle, read every figure again. It deliberately does not
 * touch the clock - hb_time_init() is not called, so a scene's clock is still the scene's business and the time
 * surfaces keep the state the harness gave them. */
void hb_sys_reread(void)
{
    s_last = 0;
    hb_sys_tick();
}

void hb_sys_tick(void)
{
    uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);
    if (s_last && now - s_last < 900) return;   // ~1 Hz
    s_last = now;
    s_st.uptime_s = (uint32_t)(now / 1000);

    int pct = 0;
    s_st.battery_src = hb_hal_power_battery(&pct, &s_st.charging) == HB_OK ? HB_SRC_MEASURED
                                                                        : HB_SRC_UNAVAILABLE;
    if (s_st.battery_src == HB_SRC_MEASURED) s_st.battery_pct = (uint8_t)pct;
    float t = 0;
    s_st.temp_src = hb_hal_power_temp(&t) == HB_OK ? HB_SRC_MEASURED : HB_SRC_UNAVAILABLE;
    if (s_st.temp_src == HB_SRC_MEASURED) s_st.cpu_temp_c = t;

    size_t total = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    size_t freeb = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    s_st.ram_src = total ? HB_SRC_MEASURED : HB_SRC_UNAVAILABLE;
    if (total) s_st.ram_pct = (uint8_t)(100 - (freeb * 100 / total));
    s_st.ram_free_kb = (uint32_t)(freeb / 1024);
    s_st.psram_free_kb = (uint32_t)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
    s_st.psram_total_kb = hb_hal_board_psram_total_kb();

    uint32_t used = 0, cap = 0;
    s_st.storage_src = (hb_hal_storage_usage(&used, &cap) == HB_OK && cap) ? HB_SRC_MEASURED
                                                                        : HB_SRC_UNAVAILABLE;
    if (s_st.storage_src == HB_SRC_MEASURED)
        s_st.storage_pct = (uint8_t)((uint64_t)used * 100 / cap);
    s_st.sd_ok = hb_hal_storage_mounted();

    size_t low = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    s_st.heap_low_kb = (uint32_t)(low / 1024);

#ifdef HB_HOST_BUILD
    /* Q302 closed: a source that cannot be measured is a state the harness has to be able to produce, or the page's
     * "--" is a branch no frame ever draws. HB_SYS_SRC=unavailable makes the three figures unreadable;
     * =declared marks them as values from the board profile rather than measurements. Host builds only. */
    {
        const char *force = getenv("HB_SYS_SRC");
        if (force && !strcmp(force, "unavailable")) {
            s_st.temp_src = s_st.ram_src = s_st.storage_src = HB_SRC_UNAVAILABLE;
        } else if (force && !strcmp(force, "declared")) {
            s_st.temp_src = s_st.ram_src = s_st.storage_src = HB_SRC_DECLARED;
        }
    }
#endif
    hb_time_poll(s_st.wifi_up);
    snprintf(s_st.clock_src, sizeof(s_st.clock_src), "%s", hb_time_source_str());
    s_st.clock_set = hb_time_clock() == HB_CLOCK_SNTP;
}

const hb_sys_state_t *hb_sys_state(void) { return &s_st; }

const char *hb_sys_time_str(void)
{
    /* A wild hour (localtime_r failing left tm uninitialised) formats up to 11
     * digits per field, so 8 bytes could not hold what %02d can print. */
    static char buf[24];
    /* Q268: this answered with the platform RTC before SNTP had ever synced, which on a fresh device is the
     * epoch - a plausible time, fifty-six years wrong, on a device whose purpose is a timestamped record. The
     * rule is that this function may only return a value the device can defend, and it is enforced here rather
     * than at each call site: three of the four callers checked the state themselves and the fourth was the
     * status strip, so a guard per call site keeps that failure available. "--:--" is the same five characters
     * as "00:00", so the strip's box does not move when the time appears. */
    if (hb_time_clock() != HB_CLOCK_SNTP) {
        snprintf(buf, sizeof(buf), "--:--");
        return buf;
    }
    time_t t = time(NULL);
    struct tm tm = { 0 };
    localtime_r(&t, &tm);
    snprintf(buf, sizeof(buf), "%02d:%02d", tm.tm_hour, tm.tm_min);
    return buf;
}

const char *hb_sys_date_str(void)
{
    /* a closed finding: the date part of a case id, formatted here for the same reason the time is - hb_sys.c is the one
     * place that decides what a defensible time is, and a caller that formats its own date has made that
     * decision for itself. "--" is what an undisciplined clock answers, and the id then says the date is not
     * part of it rather than naming a day the device cannot defend. */
    /* 32, not 8: %02d is a range the compiler cannot narrow, and the warn gate holds the worst case. */
    static char buf[32];
    if (hb_time_clock() != HB_CLOCK_SNTP) {
        snprintf(buf, sizeof(buf), "--");
        return buf;
    }
    time_t t = time(NULL);
    struct tm tm = { 0 };
    localtime_r(&t, &tm);
    snprintf(buf, sizeof(buf), "%02d%02d%02d", (tm.tm_year + 1900) % 100, tm.tm_mon + 1, tm.tm_mday);
    return buf;
}

const char *hb_sys_date_of_str(int64_t unix_ts)
{
    /* A moment the device wrote down earlier, formatted here for the reason the clock is: hb_sys.c is the one place
     * that decides what a defensible time is, and the mission page's "provisioned on first use, <day>" line was
     * formatting its own with gmtime_r and strftime until check_timefmt named it. The date is read in the device's
     * current zone, the same zone hb_sys_time_str uses, so the two lines of one screen cannot be a day apart.
     *
     * There is no state to ask about here and no guessing to do: a timestamp that is not positive is a moment the
     * device never had - hb_time_unix answers -1 for an undisciplined clock - and "--" says so rather than naming
     * 1970. */
    static char buf[24];
    static const char *MON[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    if (unix_ts <= 0) {
        snprintf(buf, sizeof(buf), "--");
        return buf;
    }
    time_t t = (time_t)unix_ts;
    struct tm tm = { 0 };
    localtime_r(&t, &tm);
    const int mon = (tm.tm_mon >= 0 && tm.tm_mon < 12) ? tm.tm_mon : 0;
    snprintf(buf, sizeof(buf), "%02d %s %04d", tm.tm_mday, MON[mon], tm.tm_year + 1900);
    return buf;
}
