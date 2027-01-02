#include <stdlib.h>
#include "hb_apps.h"
#include "hb_perm.h"
#include "hb_hal.h"
#include "hb_effect_id.h"
#include "hb_task.h"
#include "hb_app.h"
#include "hb_scanwin.h"
#include "hb_log.h"
#include "hb_netmgr.h"
#include "hb_toolkit.h"
#include "esp_timer.h"
#include "hb_theme.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

/* Wi-Fi Lab, built on the app box. This is the many-options case: ten rows, a
 * content region that carries the access point list and the channel chart, and
 * a surface that has to say how much of itself is out of view on a 135 px
 * board. Every option below does something real; the two that cannot be done
 * here say so on their own row instead of being drawn as if they worked. */

static hb_task_t s_task;
/* Q407: a lease, not a name. See hb_hal.h. */
static hb_lease_t s_lease;
static bool s_held;
static volatile bool s_dirty, s_busy;
/* Q725: the exit hook reads this. A scan that ran its whole dwell ends normally, and the hook used to
 * call that a crash - the app was restarted under the operator after every completed scan. The hook
 * now notes a crash only for a body that returned without saying what happened to it. */
static volatile bool s_completed;
/* Q401 closed: the stop the operator asked for is a request, not an outcome. The worker clears both when
 * it has actually finished, which is when the lease goes back and the screen may say IDLE. */
static volatile bool s_stopping, s_shown_busy;
static bool s_scan_progress_footer;
/* The page is the sheet's now: no box, no list widget, no chart strip. What the box's chip, its footer and its value
 * cells carried is the head's state word, the band's sentence and the rows' values. */
static lv_obj_t *s_parent;
static lv_obj_t *s_opt;         /* the app page: the options surface */
static char s_say[112];         /* the page's answer to the last thing that happened, or empty */
static uint32_t s_say_col = HB_C_TXT2;
static lv_timer_t *s_poll, *s_auto_timer;
static void refresh(void);
static void show_options(void);
static void show_list(void);
static int s_sel = -1;
static hb_wifi_ap_t s_picked;
static uint8_t s_chan[13];

/* The list as drawn, so a click maps to the access point that was drawn and not
 * to the position it had in a scan that has since been re-sorted. */
static hb_wifi_ap_t s_view[24];
/* The table's row cap, named once: the filter loop reads it, and the render harness asks for it rather than keeping a
 * second 24 (N9 - the expectation for this page hardcoded the six-fixture, so a fixture with thirty access points made
 * the page's own correct label read as a failure). */
#define HB_WIFI_VIEW_ROWS 24u
static size_t s_view_n;
/* A7: how many access points the scan found, from the HAL, before the filter and the 24-row table. s_view_n is how many
 * of them the page is drawing; the two are the same number only when nothing was filtered and nothing was cut. */
static size_t s_found;
/* A7: every window's read came back HB_OK. The scan's time belongs to the last scan that finished, not to the last
 * attempt: a timed-out read leaves the previous table in place, and re-dating it says the old list is fresh. */
static bool s_scan_ok;
/* Q853: when the table behind s_view was filled, in lv_tick milliseconds, 0 for never. The row that prints the count
 * has to print when the count was taken - "6 found" on a page whose last scan was refused is a number with no time on
 * it, and a person reads it as a fresh one. Read from the scan that filled the table, never from the clock at draw
 * time, or it would say "now" forever. */
static uint32_t s_scan_at;

/* The refusal a scan can produce, in the footer's two forms. The short form is written out, not cut from the long
 * one: a refusal that ends in dots looks like it said something, and a panel whose sentence does not fit prints the
 * short form instead (item 9b, decision 2026-12-12). */
static char s_refuse_wide[64];
/* Precedence, defined rather than raced: every press that answers a person bumps s_press_seq, and a refusal records the
 * sequence it was recorded under. tick() draws the refusal only when no press has answered since - so the press that
 * started the scan is overruled by the refusal it produced, and a press that answers after the refusal wins. One rule,
 * two writers, no ordering to get lucky about. */
static volatile unsigned s_press_seq, s_refuse_seq;
/* The short form names the holder, not the fact: "radio busy" tells a person it cannot, "held by defense" tells them
 * what to do about it. Dynamic for the same reason the wide form is - the owner is the app that has the radio. */
static char s_refuse_narrow[40];
static volatile bool s_refuse_pending, s_refuse_busy;

static uint8_t s_sort;   /* 0 RSSI, 1 SSID, 2 channel */
static uint8_t s_show;   /* 0 all, 1 open only, 2 secured only */
static uint8_t s_dwell;  /* 0 3 s, 1 6 s, 2 12 s */
static uint8_t s_auto;   /* 0 off, 1 15 s, 2 60 s */
static bool s_chart_on = true;

/* Which surface the box is showing. The options and the access point list cannot
 * share a 240 px panel without starving the options to two rows of ten, so the
 * list lives behind the Results row and the box shows one of them at a time. */
static uint8_t s_mode;   /* 0 options, 1 access point list */
/* Q422 closed: what this page may say about the radio, derived from the radio's mode rather than written once. A monitor
 * scan transmits nothing; a join associates and transmits. The page said "RX ONLY" and "nothing sent" in
 * both states, over a Join option that associates - a sentence the device could not support, next to the control
 * that falsified it. */
/* Q789: the page's own words for the two things the harness expects of it. */
static const char *const WIFI_SCAN_ROW = "Scan";
#ifdef HB_HOST_BUILD
const char *hb_app_wifi_scan_row(void) { return WIFI_SCAN_ROW; }
/* N9: how many rows this page's table holds. The harness builds the expected sort label from it and from the fixture's
 * count, so neither the cap nor the count is a literal in the harness - the page's own rule (found > rows: "S OF N";
 * else "N NETWORKS") is what the expectation has to match, and a second 24 beside it would be the same defect as the
 * six it replaces. */
size_t hb_app_wifi_view_cap(void) { return (size_t)HB_WIFI_VIEW_ROWS; }
#endif
static uint32_t mode_colour(void) { return hb_netmgr_joined() ? HB_C_OK : HB_C_TXT2; }
static const char *mode_line(void)
{
    return hb_netmgr_joined() ? "Joined: this device transmits." : "Passive scan. Nothing is transmitted.";
}
/* The short form of the same sentence, for the panels where the long one does not fit.
 * It has to keep the fact and drop only the words: "nothing sent" was the
 * short form and it repeated the chip in other words, so the panel with the least
 * room lost "Nothing is transmitted" and kept a restatement of "RX ONLY". A footer
 * earns its line by saying what the chip does not. */
static const char *mode_option(void) { return hb_netmgr_joined() ? "joined (transmits)" : "passive scan"; }

static lv_obj_t *s_page;   /* the sheet's networks page, up while the list surface is showing */
static void page_fill(void);
/* A7: the row can now carry three numbers - "%u shown of %u %u%s" - and the device build compiles with
 * -Werror=format-truncation, which is what caught this at 24 bytes. The format's worst case is 10+7+10+1+10+1 =
 * 39 characters (three %u at ten digits, one unit letter), so the buffer is 40. The counts are size_t from the
 * HAL and a scan cannot find ten digits of access points, but a buffer sized to the format states the bound
 * without capping the number, which would misreport what the page counted. */
static char s_results[40] = "none yet";

static const uint16_t DWELL_MS[] = { 3000, 6000, 12000 };
static const uint16_t AUTO_MS[] = { 0, 15000, 60000 };
static const char *const SORT_NAME[] = { "RSSI", "SSID", "CH" };
static const char *const SHOW_NAME[] = { "all", "open only", "secured only" };
static const char *const DWELL_NAME[] = { "3 s", "6 s", "12 s" };
static const char *const AUTO_NAME[] = { "off", "15 s", "60 s" };

static void page_fill_opt(void);
static void results_cb(lv_event_t *e);

/* The page's sentence, in the band above the rows: the slot every converted page puts its answer in. */
static void say(const char *text, uint32_t color)
{
    s_press_seq++;
    s_scan_progress_footer = false;
    snprintf(s_say, sizeof s_say, "%s", text ? text : "");
    s_say_col = color;
    page_fill_opt();
}

static void say_scan_progress(const char *text, uint32_t color)
{
    say(text, color);
    s_scan_progress_footer = true;
}

// The auth field is the driver's enumeration, not ours. Names for the ones a
// person will meet, and a number for anything else rather than a guess.
static const char *sec_name(uint8_t a)
{
    switch (a) {
    case 0: return "open";
    case 1: return "WEP";
    case 2: return "WPA-PSK";
    case 3: return "WPA2-PSK";
    case 4: return "WPA/WPA2";
    case 5: return "WPA2-ENT";
    case 6: return "WPA3-PSK";
    case 7: return "WPA2/WPA3";
    case 8: return "WPA3-ENT";
    default: return "other";
    }
}

/* The two things the window loop needs, and the reason the loop lives in core: the stop test and
 * the listening are the only parts that need a task and a radio, and neither needs to be in the
 * loop to be tested. */
static bool task_stop(void *ctx) { return hb_task_should_stop((hb_task_t *)ctx); }

/* A16: the scan's clock. On a device it is the real timer, so the dwell the page reports is the time the radio
 * spent rather than the sum of what the loop asked for. The render build pins esp_timer_get_time so frames can
 * be diffed, and a loop that measures time cannot run against a clock that never moves - so in that build the
 * clock is a fixed step per read, which is deterministic and terminates. Both are clocks; only one is a wall. */
static uint32_t scan_now(void *p)
{
    (void)p;
#ifdef HB_PIN_TIMER
    static uint32_t s_tick;
    s_tick += 1000;
    return s_tick;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

static hb_result_t task_window(uint32_t ms, void *ctx)
{
    (void)ctx;
    size_t n = 0;
    const hb_result_t r = hb_hal_wifi_scan(ms, &n);
    if (r != HB_OK) s_scan_ok = false;
    return r;
}

/* Q400: a task that ended is not a task that crashed. Asked on the way out, and it reads the
 * cancel flag: a stop the operator asked for raises nothing. */
static void task_exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel && !s_completed) hb_app_note_crash("wifi");
}

static void work(void *arg)
{
    (void)arg;
    s_completed = false;
    s_scan_ok = true;
    /* The audit of 18 Dec: the arbiter's way back. A lease in this app's name that is still live here belongs to a
     * run that is over - this worker has not asked for one yet, and a second worker of this app cannot exist
     * because hb_task_start refuses while the first is running. Without this the next run nested a second slot on
     * top of the leaked one and succeeded, which is how a leaked lease hides until all eight are gone. */
    hb_hal_radio_reclaim("wifi-lab", "a scan of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("wifi-lab", HB_RADIO_SCAN, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        /* Q777: every failure was reported as "radio busy" with the owner's name - and a gate refusal has no owner, so
         * the page said a radio was busy when the truth was that the device would not let it have one, and the reason
         * the gate had already logged was buried under a second line that said the wrong thing. Busy is busy; anything
         * else is named by the code that refused it. */
        if (ar == HB_ERR_BUSY) {
            HB_LOGW("wifi", "radio busy: %s", hb_hal_radio_owner());
            snprintf(s_refuse_wide, sizeof s_refuse_wide, "refused: the radio is held by %s", hb_hal_radio_owner());
            /* 16 characters of owner: the 170x320 footer's box is 146 px and "held by " is 47 of them, so the
             * longest name that still fits whole is about 16. A longer one is cut here rather than elided by the
             * label, because a cut name is still the name and dots are not. */
            snprintf(s_refuse_narrow, sizeof s_refuse_narrow, "held by %.16s", hb_hal_radio_owner());
            s_refuse_busy = true;
        } else {
            const char *why = hb_hal_radio_refusal();
            HB_LOGI("wifi", "%s", why ? why : hb_result_name(ar));
            snprintf(s_refuse_wide, sizeof s_refuse_wide, "refused: %s", why ? why : hb_result_name(ar));
            /* The gate's own short name for the decision it made, not a second table kept here. */
            snprintf(s_refuse_narrow, sizeof s_refuse_narrow, "%s",
                     hb_gate_decision_short((hb_gate_decision_t)hb_hal_radio_refusal_decision()));
            s_refuse_busy = false;
        }
        /* Item 9b: this was a log line and nothing else, so a refused scan redrew the page at IDLE with no reason on
         * it. The work runs on a task and the footer is a widget, so the task records what happened and tick(), which
         * is the UI thread, draws it. */
        s_refuse_pending = true;
        s_refuse_seq = s_press_seq;
        s_dirty = true;
        s_busy = false;
        s_completed = true;
        return;
    }
    s_held = true;
    /* The dwell in windows, asking the cancel flag before each one. It used to be a single call of
     * the whole dwell, so hb_task_cancel() set a flag that was read only after the scan had already
     * finished: a stop button that could not stop anything. */
    hb_scanwin_t w;
    const hb_result_t r = hb_scanwin_run(DWELL_MS[s_dwell], 1000u, task_stop, task_window,
                                         scan_now, &s_task, &w);
    if (r != HB_OK) HB_LOGW("wifi", "scan loop refused: %s", hb_result_name(r));
    if (w.failed != HB_OK) HB_LOGW("wifi", "scan window refused: %s - the dwell ends here", hb_result_name(w.failed));
    if (w.stopped) HB_LOGI("wifi", "scan stopped after %lu ms of %u", (unsigned long)w.ran_ms,
                           (unsigned)DWELL_MS[s_dwell]);
    /* The worker is the only releaser. The stop button used to release the lease from the UI thread
     * while this function was still inside the scan, and clear the busy flag so a second scan could
     * start over the first: two owners of one lease, which is the shape Q407 was about. */
    /* The answer is read now: a release the arbiter would not take back leaves s_held true, so the page cannot
     * say this scan let go of a radio the arbiter still has (audit item 4). */
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "wifi-lab");
    s_stopping = false;
    s_dirty = true;
    s_busy = false;
    s_completed = true;
    /* The scan that filled the table, recorded where the table was filled. A refused start returns above this line and
     * leaves the time of the last scan that did run, which is the honest answer to "how old is this count".
     *
     * A7: and a scan whose reads failed did not fill it either. A timed-out window leaves the previous table in place,
     * so re-dating here printed the old list as fresh - the age said "0s" about a scan that had just failed. A stop is
     * the same: the operator ended it, so what is on the page is still the last scan that finished. */
    if (s_scan_ok && !w.stopped) s_scan_at = lv_tick_get();
}

// Sort and filter are applied to a copy, so the scan result keeps its own order
// and the two options compose without one undoing the other.
static bool keep(const hb_wifi_ap_t *a)
{
    if (s_show == 1) return a->auth == 0;
    if (s_show == 2) return a->auth != 0;
    return true;
}

static int cmp(const void *pa, const void *pb)
{
    const hb_wifi_ap_t *a = (const hb_wifi_ap_t *)pa, *b = (const hb_wifi_ap_t *)pb;
    if (s_sort == 1) return strcmp(a->ssid, b->ssid);
    if (s_sort == 2) return (int)a->channel - (int)b->channel;
    return b->rssi - a->rssi;   // strongest first
}

static void refresh(void)
{

    hb_wifi_ap_t aps[24];
    size_t n = hb_hal_wifi_results(aps, 24);
    /* A7: what the scan found, before the table's 24 rows and before the filter. */
    s_found = hb_hal_wifi_found();
    if (s_found < n) s_found = n;
    s_view_n = 0;
    for (size_t i = 0; i < n && s_view_n < HB_WIFI_VIEW_ROWS; i++) if (keep(&aps[i])) s_view[s_view_n++] = aps[i];
    qsort(s_view, s_view_n, sizeof s_view[0], cmp);

    // Channel occupancy: how many access points sit on each of the thirteen
    // 2.4 GHz channels, with the selected one in the accent.
    // A count is not a measurement: an empty channel and a channel nobody
    // scanned draw the same bar, so this is occupancy by access point count and
    // not channel analysis. docs/DETECTION-MODULES.md says what building
    // that would take.
    memset(s_chan, 0, sizeof s_chan);
    for (size_t i = 0; i < n; i++) {
        uint8_t ch = aps[i].channel;
        if (ch >= 1 && ch <= 13) s_chan[ch - 1]++;
    }

    // With nothing picked, follow the strongest access point in view: the trace
    // is live from the first scan instead of waiting for someone to turn a knob.
    if (s_sel < 0 && s_view_n > 0) {
        s_sel = 0;
        s_picked = s_view[0];
    }
    if (s_view_n > 0 && (size_t)s_sel < s_view_n) s_picked = s_view[s_sel];

    // The options surface carries the count, so a scan that finished while the
    // list was open still says how much it found when the options come back.
    /* Q853: the count carries the time it was taken, and a page that has never scanned says so rather than printing a
     * zero - "0 found" and "never looked" are different facts and this row had one form for both. */
    if (s_scan_at == 0) {
        /* No count at all before a scan: the number has no meaning yet, and a row that shows one invites the reader to
         * wonder what it counts. "0 found" and "never looked" are different facts; so are "6 found" and "nothing has
         * looked yet". */
        snprintf(s_results, sizeof s_results, "no scan yet");
    } else {
        const uint32_t age_s = (uint32_t)((lv_tick_get() - s_scan_at) / 1000u);
        /* A7: the row said "6 found" about the six rows it drew, which is the same number only when nothing was
         * filtered and nothing was cut. When the two differ the row says both, because "24 found" over a scan of 30
         * is the page reporting its own table as the world. */
        const char *unit = age_s < 60u ? "s" : (age_s < 3600u ? "m" : "h");
        const unsigned age = age_s < 60u ? (unsigned)age_s : (age_s < 3600u ? (unsigned)(age_s / 60u) : (unsigned)(age_s / 3600u));
        if (s_found > s_view_n) {
            snprintf(s_results, sizeof s_results, "%u shown of %u %u%s", (unsigned)s_view_n, (unsigned)s_found, age, unit);
        } else {
            snprintf(s_results, sizeof s_results, "%u found %u%s", (unsigned)s_view_n, age, unit);
        }
    }
    if (s_page) page_fill();
    else if (s_opt) page_fill_opt();
}

static const char *state_word(void)
{
    /* One word for the state the page is in, the sheet's shape for it. The box drew the same fact into a chip; the words
     * are the box's own. The mode (RX ONLY / STA) is a row of its own, because it is a fact about the radio rather than a
     * state of this page. */
    if (s_busy) return s_stopping ? "STOPPING" : "SCANNING";
    /* The 18 Dec audit, item 16: this read a crash counter that never resets, so one crash marked the page FAILED for
     * the rest of the boot - including while a later scan was finishing normally. The word follows the manager's
     * state: FAILED is what hb_app_state() says after the restart was spent, and a device that recovered says IDLE
     * because it is up. */
    if (hb_app_state("wifi") == HB_APP_FAILED) return "FAILED";
    return "IDLE";
}

#ifdef HB_HOST_BUILD
/* A10: the wedge, drivable. The harness sets the flag a running scan would have set, leaves the app the way back does,
 * and reads the word the page would draw - which is the only way to show this state without a crash on a board. */
void hb_app_wifi_test_busy(bool busy) { s_busy = busy; s_stopping = false; s_completed = !busy; }
const char *hb_app_wifi_state_word(void) { return state_word(); }
#endif

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    /* The page follows the task, not the button: SCANNING while it runs, STOPPING once a stop has been asked for, and
     * IDLE only after the worker has released the radio and cleared the busy flag. The word and the sentence are one
     * build, so they cannot disagree about which state they are showing. */
    static const char *shown_word;
    const char *now = state_word();
    const bool word_moved = (shown_word != now);
    shown_word = now;
    if (word_moved) s_shown_busy = s_busy;
    /* The sentence follows the work, not the word. A scan that starts and finishes inside one poll interval (the
     * harness fixture takes under 400 ms, the interval is 400) never shows SCANNING, so a clear keyed on the state
     * word moving never ran: the band said "scanning for 3 s" over a Results row that already read "6 found 0s".
     * The band is cleared whenever the work is over and the band is still carrying its progress. */
    if (!s_busy && s_scan_progress_footer) {
        s_scan_progress_footer = false;
        snprintf(s_say, sizeof s_say, "%s", mode_line());
        s_say_col = mode_colour();
        if (s_opt) page_fill_opt();
    } else if (word_moved) {
        if (s_opt) page_fill_opt();
    }
    if (s_dirty) { s_dirty = false; refresh(); }
    /* Drawn here rather than from the scan task: the band is a widget and the task is not the UI thread. */
    if (s_refuse_pending && s_refuse_seq == s_press_seq) {
        s_refuse_pending = false;
        const bool narrow = lv_display_get_horizontal_resolution(NULL) < 220;
        snprintf(s_say, sizeof s_say, "%s", narrow ? s_refuse_narrow : s_refuse_wide);
        s_say_col = HB_C_WARN;
        if (s_opt) page_fill_opt();
    }
}

// --- options -------------------------------------------------------------

static void scan_cb(lv_event_t *e)
{
    (void)e;
    if (s_busy) { say_scan_progress("scan already running", HB_C_WARN); return; }
    s_busy = true;
    char b[64];
    snprintf(b, sizeof(b), "scanning for %u s", DWELL_MS[s_dwell] / 1000);
    s_shown_busy = true;
    say_scan_progress(b, HB_C_TXT2);
    /* A refused start used to leave the page SCANNING forever, because the caller
     * set its own busy flag and never read the result (Q12). */
    hb_task_set_exit(&s_task, task_exited, NULL);
    const hb_result_t started = hb_task_start(&s_task, "wifi_scan", work, NULL, 6144, 4);
    if (started != HB_OK) {
        s_busy = false;
        /* UI-COPY-01: "a scan is already running" was elided to "a scan is already runn..." on three of the five
         * boards, because the strip note is one line and shares its width with the clock and the SIM tag. The same
         * fact in the words this file already uses four lines above fits every panel. */
        say(started == HB_ERR_STATE ? "scan already running" : "no memory for the scan task",
            HB_C_WARN);
    }
}

static void join_cb(lv_event_t *e)
{
    (void)e;
    if (s_sel < 0) { say("pick an access point", HB_C_WARN); return; }
    if (s_picked.auth != 0) {
        // There is no keyboard on this board, so a key is typed at the console and
        // the screen says exactly that instead of opening a dead dialog.
        char b[96];
        snprintf(b, sizeof(b), "%s needs a key: console 'join <ssid> <pass>'", s_picked.ssid);
        say(b, HB_C_WARN);
        return;
    }
    /* Q422 closed: the access point picked, by BSSID. Joining by SSID alone let the driver choose, so the AP whose signal,
     * channel and security the person was reading was not necessarily the AP they associated with. */
    hb_result_t r = hb_netmgr_join_bssid(s_picked.ssid, NULL, s_picked.bssid);
    /* The size of the page's answer slot, not 80: an SSID is up to 32 bytes and the scope sentence
     * below is 58 before it, so the longest of the three lines here is 91 with its terminator. At 80
     * the compiler could see the scope line truncate and the warn gate failed on it - the end of that
     * sentence is the instruction the person needs, which is the part a truncation would have
     * dropped. Sizing it to s_say also means the copy into the slot cannot truncate either. */
    char b[sizeof s_say];
    if (r == HB_OK)
        snprintf(b, sizeof(b), "joining %s %02x:%02x:%02x:%02x:%02x:%02x", s_picked.ssid,
                 s_picked.bssid[0], s_picked.bssid[1], s_picked.bssid[2],
                 s_picked.bssid[3], s_picked.bssid[4], s_picked.bssid[5]);
    else if (r == HB_ERR_PERM) {
        /* N1: the gate's own decision, printed as the gate words it. This line used to print the scope sentence for
         * every permission refusal - the capability that was never granted and the disowned image included - and sent
         * the person to the console for a token that cannot change a permission. The row is C36: the device is a
         * client of a network that already exists, not a transmitter, which is why a join is not C13. The scope
         * decision keeps the sentence that says where the token comes from, because the gate's own words do not. */
        const int d = hb_hal_radio_refusal_decision();
        if (d == HB_GATE_REFUSED_SCOPE || d == HB_GATE_REFUSED_TOKEN) {
            snprintf(b, sizeof(b), "%s needs a scope: 'token' on the serial console installs one", s_picked.ssid);
        } else {
            const char *why = hb_hal_radio_refusal();
            snprintf(b, sizeof(b), "%s", why ? why : "refused: the gate recorded no decision");
        }
    }
    else snprintf(b, sizeof(b), "cannot join %s (%d)", s_picked.ssid, (int)r);
    say(b, r == HB_OK ? HB_C_OK : HB_C_WARN);
}

static void stop_cb(lv_event_t *e)
{
    (void)e;
    if (!s_busy) { say("nothing to stop", HB_C_TXT2); return; }
    /* A request, not a result. The lease stays held until the worker leaves its window and releases
     * it, and the screen says STOPPING until then, because "scan stopped" was a sentence the page
     * could not support while the radio was still listening. */
    hb_task_cancel(&s_task);
    s_stopping = true;
    say_scan_progress("stopping: radio released when the scan ends", HB_C_TXT2);
}

static void auto_cb(lv_timer_t *t)
{
    (void)t;
    if (!s_busy) scan_cb(NULL);
}

static void auto_arm(void)
{
    if (s_auto == 0) {
        if (s_auto_timer) { lv_timer_delete(s_auto_timer); s_auto_timer = NULL; }
        return;
    }
    if (!s_auto_timer) {
        s_auto_timer = lv_timer_create(auto_cb, AUTO_MS[s_auto], NULL);
        return;
    }
    lv_timer_set_period(s_auto_timer, AUTO_MS[s_auto]);
}

static void cycle_cb(lv_event_t *e)
{
    uint8_t *v = (uint8_t *)lv_event_get_user_data(e);
    const char *key = NULL;
    const char *val = NULL;
    if (!v) return;
    if (v == &s_sort)  { s_sort = (uint8_t)((s_sort + 1) % 3);   key = "Sort";  val = SORT_NAME[s_sort]; }
    if (v == &s_show)  { s_show = (uint8_t)((s_show + 1) % 3);   key = "Show";  val = SHOW_NAME[s_show]; }
    if (v == &s_dwell) { s_dwell = (uint8_t)((s_dwell + 1) % 3); key = "Dwell"; val = DWELL_NAME[s_dwell]; }
    if (v == &s_auto)  { s_auto = (uint8_t)((s_auto + 1) % 3);   key = "Auto";  val = AUTO_NAME[s_auto]; }
    (void)key; (void)val;   /* the rows read their values from the state these set, so there is no cell to write */
    if (v == &s_auto) auto_arm();
    s_sel = -1;
    refresh();
}

static void chart_cb(lv_event_t *e)
{
    (void)e;
    s_chart_on = !s_chart_on;
    say(s_chart_on ? "channel chart shown" : "channel chart hidden", HB_C_TXT2);
}

/* The options surface: the sheet's page, one row per option. The eleven rows are the box's eleven options in the box's
 * order and with the box's words; the two that cannot be done here say so on their own row, as they did. */
static void page_fill_opt(void)
{
    if (!s_parent) return;
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);

    /* The band carries the page's sentence: what just happened if anything did, otherwise the sentence about the radio
     * the box kept in its footer. */
    const char *line = s_say[0] ? s_say : mode_line();
    const uint32_t line_col = s_say[0] ? s_say_col : mode_colour();
    int16_t band_h = 0;
    {
        lv_point_t sz;
        lv_txt_get_size(&sz, line, hb_font_for_cell(5), 0, 0, (lv_coord_t)(W - 14), LV_TEXT_FLAG_NONE);
        band_h = (int16_t)(sz.y + 5);
        const int16_t one = (int16_t)hb_sheet_say_h();
        if (band_h < one) band_h = one;
    }
    hb_sheet_page_reserve(band_h);

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > RADIO > WI-FI", "WI-FI", state_word());
    s_opt = pg.page;
    lv_obj_t *body = pg.body;

    {
        lv_obj_t *b = hb_label(pg.page, line, line_col, hb_font_for_cell(5));
        lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(b, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(b, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(b, 2, 0);
        lv_obj_set_style_pad_top(b, 1, 0);
        hb_sheet_say_note(line);
    }

    struct row { const char *t; const char *v; uint32_t col; lv_event_cb_t cb; void *ud; bool inert; };
    const struct row rows[] = {
        { WIFI_SCAN_ROW, "run",                    HB_C_BLUE, scan_cb,     NULL,     false },
        { "Results",  s_results,                HB_C_BLUE, results_cb,  NULL,     false },
        { "Join",     "selected",               HB_C_BLUE, join_cb,     NULL,     false },
        { "Stop",     "cancel",                 HB_C_BLUE, stop_cb,     NULL,     false },
        { "Sort",     SORT_NAME[s_sort],        HB_C_TXT2, cycle_cb,    &s_sort,  false },
        { "Show",     SHOW_NAME[s_show],        HB_C_TXT2, cycle_cb,    &s_show,  false },
        { "Dwell",    DWELL_NAME[s_dwell],      HB_C_TXT2, cycle_cb,    &s_dwell, false },
        { "Auto",     AUTO_NAME[s_auto],        HB_C_TXT2, cycle_cb,    &s_auto,  false },
        { "Chart",    s_chart_on ? "on" : "off", HB_C_TXT2, chart_cb,   NULL,     false },
        { "Band",     "2.4 GHz",                HB_C_TXT2, NULL,        NULL,     true  },
        { "Mode",     mode_option(),            HB_C_TXT2, NULL,        NULL,     true  },
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        lv_obj_t *r = hb_sheet_row(body, rows[i].t, NULL, rows[i].v, rows[i].col, !rows[i].inert);
        if (!r) continue;
        if (rows[i].inert) { hb_sheet_row_inert(r); continue; }
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(r, rows[i].cb, LV_EVENT_CLICKED, rows[i].ud);
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    /* The sheet's page is the whole surface: its head is the page's only header, and the box that drew the head, the
     * chip, the footer and the value cells is gone. */
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    s_opt = NULL;
    page_fill_opt();
    s_poll = lv_timer_create(poll_cb, 400, NULL);
    refresh();
    return s_opt;
}

static void results_cb(lv_event_t *e)
{
    (void)e;
    show_list();
}

/* The options surface. Every row is one fact or one control, and the count in the
 * counter says how many are out of view rather than looking like a short list. */
static void show_options(void)
{
    s_mode = 0;
    if (s_opt) lv_obj_clear_flag(s_opt, LV_OBJ_FLAG_HIDDEN);
    page_fill_opt();
}

/* ---- the sheet's networks page (docs/DESIGN/sheet/06-wi-fi-networks-found.png) ----
 * Head, the order the list is in, one row per network, BACK as the last row, the three-cell footer. A row
 * carries the name, the channel and security under it, a four-bar strength meter and the reading. A panel
 * too short for two lines in a row draws the same row on one line. Nothing is invented: the channel, the
 * security and the dBm are what the scan returned, and the four bars are the dBm in four steps. */
static void page_back_cb(lv_event_t *e)
{
    (void)e;
    if (s_page) { lv_obj_delete(s_page); s_page = NULL; }
    hb_ui_declare_back_place("footer");
    show_options();
}

static void page_pick_cb(lv_event_t *e)
{
    const int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (i < 0 || (size_t)i >= s_view_n) return;
    s_sel = i;
    s_picked = s_view[i];
}

static uint8_t bars_for(int8_t rssi) { return rssi >= -60 ? 4 : rssi >= -70 ? 3 : rssi >= -80 ? 2 : 1; }

/* One row of the networks page: same paint, same border, same focus colour as every row on the page, so the two cannot
 * drift apart. The four bars at its right are the one thing on this page a sheet row cannot carry - see the OPEN note in
 * app_ble.c, where the same fact is drawn as a number only. */
static lv_obj_t *page_row(lv_obj_t *parent, lv_coord_t w, int16_t h, bool selected)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, w, h);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_BG2), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(r, 4, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, hb_hex(selected ? HB_C_BLUE : HB_C_LINE), 0);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    return r;
}

/* A network row that takes focus is brought into the list's view: the list scrolls now, so a focus that moved
 * below the fold would otherwise leave the glass showing the same rows it showed before the turn. */
static void page_row_focus_cb(lv_event_t *e) { lv_obj_scroll_to_view(lv_event_get_target(e), LV_ANIM_OFF); }

static void page_fill(void)
{
    if (!s_page) return;
    lv_obj_clean(s_page);
    lv_obj_update_layout(s_page);
    const int16_t W = (int16_t)lv_obj_get_width(s_page), H = (int16_t)lv_obj_get_height(s_page);
    const lv_font_t *nf = hb_font_for_cell(8), *df = hb_font_for_cell(7);
    const int16_t M = 5, head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    /* The head word is the app's state, the same word the options page carries: a scan can be running while this list is
     * up, and a list with no word on it was the one gap the five hand-drawn pages all had. */
    hb_sheet_head(s_page, W, 1, "QAREEN > RADIO > WI-FI", "NETWORKS FOUND", state_word(), df);
    /* A7: "%s - %u OF %u" is 15+3+10+4+10 = 42 characters at the format's worst case ("STRONGEST FIRST", two
     * %u at ten digits), so the header is 48 and the device build has no truncation to report. */
    char sect[48];
    /* A7: the header counts the rows it heads, and when the scan found more than the table holds the header says both -
     * "24 OF 30 NETWORKS" - because a list of 24 that calls itself 24 networks is the page reporting its own table as
     * the world. */
    if (s_found > s_view_n) {
        snprintf(sect, sizeof sect, "%s - %u OF %u", s_sort == 0 ? "STRONGEST FIRST" : s_sort == 1 ? "A TO Z" : "BY CHANNEL",
                 (unsigned)s_view_n, (unsigned)s_found);
    } else {
        snprintf(sect, sizeof sect, "%s - %u NETWORK%s", s_sort == 0 ? "STRONGEST FIRST" : s_sort == 1 ? "A TO Z" : "BY CHANNEL",
                 (unsigned)s_view_n, s_view_n == 1 ? "" : "S");
    }
    lv_obj_t *sl = hb_label(s_page, sect, HB_C_BLUE, df);
    const int16_t sect_y = (int16_t)(head_h + 4);
    lv_obj_set_pos(sl, M, sect_y);
    const int16_t top = (int16_t)(sect_y + df->line_height + 4);
    const int16_t foot_y = (int16_t)(H - foot_h);
    const int16_t area_h = (int16_t)(foot_y - 3 - top);
    /* The list's rows are pitched for the tallest name face it will draw. A network can be named in Arabic, and the
     * Arabic face is 24 px of line where the Latin one is 9: a list pitched for Latin drew that name outside its row
     * above and below, and cut it (T2/T13 on the results frame). The pitch is one number for the list because a list of
     * uneven rows is not a list, so one Arabic name pitches the page - and the Latin rows in it keep their own face and
     * simply have more air. */
    const lv_font_t *nface = nf;
    for (size_t i = 0; i < s_view_n; i++) {
        if (hb_text_is_arabic(s_view[i].ssid)) { nface = hb_font_for_text(s_view[i].ssid, nf); break; }
    }
    const int16_t two_h = (int16_t)(nface->line_height + 1 + df->line_height + 2 * 3 + 2);
    const int16_t one_h = (int16_t)(nface->line_height + 3);
    const bool two = area_h >= 3 * (two_h + 2);
    const int16_t row_h = two ? two_h : one_h;
    const int16_t gap = 2;
    const int16_t whole = (int16_t)((area_h + gap) / (row_h + gap));
    /* BACK is the last row of the viewport, not the last row of the list: the list scrolls, so a BACK row inside
     * it goes below the fold on any panel that cannot hold every network, and a back control that is not on the
     * glass is the thing check_back exists to catch. One row is given up to it and the networks scroll above it.
     * On a panel that holds a single row there is nothing to give up, so BACK stays in the list. */
    const bool pin = whole > 1;
    const int16_t net_rows = pin ? (int16_t)(whole - 1) : whole;
    lv_obj_t *list = lv_obj_create(s_page);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, M, top);
    /* The box is one bar wide wider than the rows, with that width as padding: the rows keep exactly the width and
     * the x they had, and the overflow bar lands in the page's right margin, where the sheet draws nothing. Padding
     * the rows themselves would have narrowed them and cut the dBm reading at their right edge. */
    lv_obj_set_size(list, (lv_coord_t)(W - M), (lv_coord_t)(net_rows * (row_h + gap) - gap));
    lv_obj_set_style_pad_right(list, 5, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, gap, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    /* The sheet draws no overflow state, so the tree's own rule for a scrollable container governs here: a 4 px
     * bar of the dim colour at 70%, and AUTO so it is drawn only when the list really holds more than the panel
     * shows. Recorded as a named exception in docs/DESIGN/sheet/README.md, with that reason. */
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(list, 0, LV_PART_SCROLLBAR);
    lv_obj_add_flag(list, LV_OBJ_FLAG_USER_4);
    lv_group_t *grp = hb_ui_group();
    /* BACK is the first row when it cannot be pinned. It used to be the last row of the list on a panel that holds a
     * single row, and a taller pitch - the Arabic name's face makes the row 42 px - left it below the fold, so the frame
     * drew no back control at all and check_back went red on cardputer. First means on the glass, and the networks
     * scroll after it. */
    const bool back_first = !pin;
    for (size_t i = 0; i < (pin ? s_view_n : s_view_n + 1); i++) {
        const bool is_back = !pin && (back_first ? i == 0 : i == s_view_n);
        const size_t ni = back_first ? i - 1 : i;
        lv_obj_t *r = page_row(list, lv_pct(100), row_h, !is_back && ni == (size_t)s_sel);
        const int16_t iw = (int16_t)(W - 2 * M - 2 - 2 * 5);
        if (is_back) {
            lv_obj_t *l = hb_label(r, "BACK", HB_C_TXT, nf);
            lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
            lv_obj_add_event_cb(r, page_back_cb, LV_EVENT_CLICKED, NULL);
            hb_ui_mark_back(r, "row");
        } else {
            const hb_wifi_ap_t *ap = &s_view[ni];
            char det[32], val[12];
            snprintf(det, sizeof det, "CH %u - %s", (unsigned)ap->channel, sec_name(ap->auth));
            for (char *q = det; *q; q++) if (*q >= 'a' && *q <= 'z') *q = (char)(*q - 32);
            snprintf(val, sizeof val, "%d dBm", (int)ap->rssi);
            const int16_t vw = (int16_t)(hb_text_w(val, df) + 1);
            const int16_t barsw = 14;
            const int16_t right = (int16_t)(vw + 4 + barsw);
            /* A network can be named in Arabic. The row is drawn on the face the string needs and through the path
             * LVGL shapes on, so what the person sees is joined letters rather than isolated ones - the Latin rows are
             * untouched, because hb_font_for_text hands back the face they already had and the formatted path draws a
             * Latin string byte for byte. See docs/ARABIC.md. */
            const char *nm_txt = ap->ssid[0] ? ap->ssid : "<hidden>";
            const lv_font_t *nm_f = hb_font_for_text(nm_txt, nf);
            lv_obj_t *nm = hb_label_shaped(r, nm_txt, HB_C_TXT, nm_f);
            lv_obj_t *dt = hb_label(r, det, HB_C_TXT2, df);
            if (two) {
                const int16_t y0 = (int16_t)((row_h - 2 - (nm_f->line_height + 1 + df->line_height)) / 2);
                lv_obj_set_pos(nm, 5, y0);
                lv_obj_set_size(nm, (lv_coord_t)(iw - right - 3), nm_f->line_height);
                lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
                lv_obj_set_pos(dt, 5, (lv_coord_t)(y0 + nm_f->line_height + 1));
                lv_obj_set_size(dt, (lv_coord_t)(iw - right - 3), df->line_height);
                lv_label_set_long_mode(dt, LV_LABEL_LONG_DOT);
            } else {
                const int16_t dw = (int16_t)(hb_text_w(det, df) + 1);
                const int16_t nw_max = (int16_t)(iw - right - dw - 12);
                const int16_t nw = (int16_t)(hb_text_w(nm_txt, nm_f) + 1);
                const int16_t use = nw < nw_max ? nw : nw_max;
                lv_obj_set_pos(nm, 5, (lv_coord_t)((row_h - 2 - nm_f->line_height) / 2));
                lv_obj_set_size(nm, use, nm_f->line_height);
                lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
                lv_obj_set_pos(dt, (lv_coord_t)(5 + use + 6), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
                lv_obj_set_size(dt, dw, df->line_height);
            }
            lv_obj_t *vl = hb_label(r, val, HB_C_TXT2, df);
            lv_obj_set_pos(vl, (lv_coord_t)(iw + 5 - vw), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
            const uint8_t nb = bars_for(ap->rssi);
            for (uint8_t k = 0; k < 4; k++) {
                lv_obj_t *b = lv_obj_create(r);
                lv_obj_remove_style_all(b);
                const int16_t bh = (int16_t)(3 + 2 * k);
                lv_obj_set_size(b, 2, bh);
                lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_pos(b, (lv_coord_t)(iw + 5 - right + k * 3), (lv_coord_t)((row_h - 2 + 9) / 2 - bh));
                lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
                lv_obj_set_style_bg_color(b, hb_hex(k < nb ? HB_C_OK : HB_C_LINE), 0);
            }
            lv_obj_add_event_cb(r, page_pick_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        }
        lv_obj_add_event_cb(r, page_row_focus_cb, LV_EVENT_FOCUSED, NULL);
        if (grp) lv_group_add_obj(grp, r);
    }
    /* The row the list gave up is the page's BACK, and it is drawn under the list rather than inside it. The list
     * scrolls, so a BACK row in it goes below the fold on any panel that cannot hold every network - and a back control
     * that is not on the glass is the thing check_back exists to catch. The list already stopped one row short of the
     * area for it (net_rows above), so the row lands in space that was being left empty: this page draws 0 back
     * controls on every board until it is drawn here. On a panel that holds a single row there is nothing to give up,
     * so BACK is the list's first row instead, and this one is not drawn. The footer below is words about gestures; it
     * is not the control, and it must not become one - the cell would take the person out of the app instead of back to
     * the options page this list sits on. */
    if (pin) {
        lv_obj_t *r = page_row(s_page, (lv_coord_t)(W - 2 * M), row_h, false);
        lv_obj_set_pos(r, M, (lv_coord_t)(top + net_rows * (row_h + gap)));
        lv_obj_t *l = hb_label(r, "BACK", HB_C_TXT, nf);
        lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_add_event_cb(r, page_back_cb, LV_EVENT_CLICKED, NULL);
        hb_ui_mark_back(r, "row");
        if (grp) lv_group_add_obj(grp, r);
    }
    /* Two cells, like every converted page. The middle cell said PRESS SELECT, which names the control rather than an
     * action: selecting is what pressing a row does, and the row is where it is done. */
    const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
    const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
    hb_sheet_footer(s_page, W, foot_y, acts, cols, 2, df);
}

/* The access point list is the sheet's networks page, built over the box and in place of it. */
/* The shell deletes a hosted page at a transition before this app's stop() runs, so the pointer goes with it. */
static void page_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != s_page) return;
    s_page = NULL;
}

static void show_list(void)
{
    s_mode = 1;
    /* This page's back is the row it draws under the list, not the footer cell, and the record has to say so: the
     * declaration is set here because this surface is opened from the options page, whose own back is the footer. */
    hb_ui_declare_back_place("row");
    /* The options page goes off the glass while the networks page is up. It used to be the box that was hidden; the box
     * is gone, and a page left visible under another is a frame with two pages in it - 83 findings on the first frame
     * this scene drew. */
    if (s_opt) lv_obj_add_flag(s_opt, LV_OBJ_FLAG_HIDDEN);
    if (s_page) lv_obj_delete(s_page);
    /* The networks page is the column's child, not the screen's: same rectangle, one container instead of two (D149).
     * The shell deletes a hosted page at a transition before stop() runs, so the pointer goes with it. */
    s_page = hb_ui_page_begin();
    if (!s_page) return;
    lv_obj_add_event_cb(s_page, page_deleted, LV_EVENT_DELETE, NULL);
    lv_obj_clear_flag(s_page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_page, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(s_page, LV_OPA_COVER, 0);
    refresh();
}

static hb_result_t start(void)
{
    /* A10: the flags a scan sets are reset on the way in as well as on the way out. hb_app relaunches an app without
     * resetting its statics, so a worker that died mid-scan left s_busy set and this page said SCANNING - with no scan
     * running, and the Scan row answering "scan already running" for the rest of the boot. */
    s_busy = false;
    s_stopping = false;
    s_completed = false;
    s_dirty = true;
    return HB_OK;
}

static void stop(void)
{
    /* Cancel only: the worker holds the lease and is the one that gives it back, here as on the
     * stop button. Releasing from the page teardown released a radio another thread was using. */
    hb_task_cancel(&s_task);
    if (s_poll) { lv_timer_delete(s_poll); s_poll = NULL; }
    if (s_auto_timer) { lv_timer_delete(s_auto_timer); s_auto_timer = NULL; }
    /* The 18 Dec audit, item 14: the chrome was shown again only when the networks page had been opened, so a person
     * who left Wi-Fi without opening Results left the shell's app chrome hidden and a back declaration for a control
     * that was no longer up - which the next page inherited. app_ble clears both unconditionally; this does too. */
    if (s_page) { lv_obj_delete(s_page); s_page = NULL; }
    hb_ui_app_chrome_hide(false);
    s_parent = NULL;
    s_opt = NULL;
    s_mode = 0;
    s_sel = -1;
    /* A10: the wedge. A scan in flight when the app is left - or a worker that crashed before its own exit path - left
     * s_busy and s_stopping set for the rest of the boot, because only the worker's success path and the failed-start
     * branch cleared them. The page then said SCANNING with nothing running and the Scan row refused every press. The
     * worker is still the only releaser of the lease; these are this module's own flags, and they belong to the page
     * that is being torn down. */
    s_busy = false;
    s_stopping = false;
    s_completed = true;
}

/* Q886: no permission, because this page reads no IP network. Its scan is passive and its join is a transmit,
 * gated by HB_EFFECT_WIFI_JOIN and the radio lease - neither of which is a read of a network. The bit it used to
 * hold stays in the table, unconsumed, until A5's socket layer declares it. */
static const hb_app_t APP = {
    .id = "wifi", .name = "Wi-Fi", .summary = "Discovery, channel and signal analysis",
    .cat = HB_CAT_RADIO, .perms = 0, .icon = "wifi",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_wifi_register(void) { return hb_app_register(&APP); }
