/* A8 DRONE WATCH: the app. It reads Remote ID out of the frames the monitor already receives and says which of them is
 * a drone that named itself, where it says it is, and how far away the signal says it is.
 *
 * The page's rules, from docs/DESIGN/drone-watch.md:
 *  - the count comes first, because "1 drone in 40 s" is the measurement and the rows are its detail;
 *  - a row carries the drone's own ID, the operator position when the drone broadcasts one, and a distance that is
 *    marked as an estimate on the same line as the number, because signal strength is not a rangefinder;
 *  - a pack that arrived cut off is a row that says so - "advert seen, message incomplete" - and not a dropped frame,
 *    because a drone whose ID did not decode is the one worth looking at;
 *  - the coverage line is on every state: Remote ID only, so a drone that does not broadcast one, or one on a band this
 *    receiver does not dwell on, is invisible, and this page cannot clear the sky;
 *  - it transmits nothing and joins nothing: the only effect is HB_EFFECT_RADIO_RX.
 */
#include "hb_apps.h"
#include "hb_rid.h"
#include "hb_hal.h"
#include "hb_region.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>
#ifndef HB_HOST_BUILD
#include <esp_timer.h>
#endif

#define DRONE_ROWS 4
#define DRONE_QUIET_S 20u

typedef struct {
    char uas_id[HB_RID_ID_LEN + 1];
    uint8_t id_type;
    bool has_id;
    bool has_operator;
    bool has_location;
    bool incomplete;
    int16_t rssi;
    uint16_t sightings;
    uint16_t distance_m;
    int32_t lat_e7, lon_e7;
} drone_t;

static lv_obj_t *s_page, *s_parent;
static hb_lease_t s_lease;
static bool s_held, s_monitoring, s_refused;
static char s_refusal[96];
static lv_timer_t *s_poll;
static uint16_t s_chan;
static uint32_t s_frames, s_first_ms, s_last_ms, s_incomplete;
static drone_t s_drones[DRONE_ROWS];
static size_t s_ndrones, s_more;

static uint32_t now_ms(void)
{
#ifdef HB_HOST_BUILD
    return 0;
#else
    return (uint32_t)(esp_timer_get_time() / 1000);
#endif
}

/* The distance estimate, and the assumption it rests on, in one place: a transmitter 1 m away reads -59 dBm, and every
 * 20 dB further is a factor of ten. That is free-space path loss with the exponent fixed at 2, which is the assumption
 * the page states; a room with walls in it is not free space, so the number is an estimate and the row draws it with a
 * tilde. Integer arithmetic and a table, because the device has no libm in this path and a page that printed a
 * floating-point metre would be claiming a precision it does not have. */
#define DRONE_RSSI_REF (-59)

static uint16_t distance_estimate(int16_t rssi)
{
    /* tenths of the factor for 0..19 dB past a decade, so the whole estimate is integer */
    static const uint16_t factor10[20] = { 10, 11, 13, 14, 16, 18, 20, 22, 25, 28,
                                           32, 35, 40, 45, 50, 56, 63, 71, 79, 89 };
    int over = DRONE_RSSI_REF - (int)rssi;
    if (over <= 0) return 1;                 /* at or above the reference: one metre is the floor of the estimate */
    uint32_t m = 1;
    while (over >= 20 && m < 10000u) {
        m *= 10u;
        over -= 20;
    }
    return (uint16_t)((m * factor10[over] + 5u) / 10u);
}

static drone_t *row_for(const char *id, bool has_id)
{
    for (size_t i = 0; i < s_ndrones; i++) {
        if (has_id && s_drones[i].has_id && strcmp(s_drones[i].uas_id, id) == 0) return &s_drones[i];
        if (!has_id && !s_drones[i].has_id) return &s_drones[i];
    }
    if (s_ndrones >= DRONE_ROWS) {
        s_more++;
        return NULL;
    }
    drone_t *d = &s_drones[s_ndrones++];
    memset(d, 0, sizeof *d);
    d->has_id = has_id;
    if (has_id) snprintf(d->uas_id, sizeof d->uas_id, "%s", id);
    return d;
}

static void frame_cb(const uint8_t *f, int len, int8_t rssi, uint8_t channel)
{
    (void)channel;
    if (len <= 0) return;
    const uint32_t t = now_ms();
    hb_rid_pack_t p;
    if (!hb_rid_from_beacon(f, (size_t)len, &p)) {
        /* Every access point in range is a beacon without the element. The page counts what it heard so the empty
         * state can say how much it listened to, and does not draw a row for any of it. */
        if (s_frames == 0) s_first_ms = t;
        s_last_ms = t;
        s_frames++;
        return;
    }
    if (s_frames == 0) s_first_ms = t;
    s_last_ms = t;
    s_frames++;
    if (!p.complete) s_incomplete++;

    drone_t *d = row_for(p.uas_id, p.has_basic_id && p.uas_id[0]);
    if (!d) return;
    d->rssi = rssi;
    d->sightings++;
    d->distance_m = distance_estimate(rssi);
    d->incomplete = !p.complete;
    d->id_type = p.id_type;
    if (p.has_operator) {
        d->has_operator = true;
    }
    if (p.has_location) {
        d->has_location = true;
        d->lat_e7 = p.lat_e7;
        d->lon_e7 = p.lon_e7;
    }
}

static hb_result_t begin_watch(void)
{
    if (s_monitoring) return HB_OK;
    hb_hal_radio_reclaim("drone", "a watch of this app ended without giving the radio back");
    const hb_result_t ar = hb_hal_radio_acquire("drone", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        char what[96];
        if (ar == HB_ERR_BUSY) snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        else snprintf(what, sizeof(what), "%s", hb_hal_radio_refusal() ? hb_hal_radio_refusal() : hb_result_name(ar));
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "%s", what);
        return HB_OK;   /* the page draws the refusal in its band; a refusal is not a start failure */
    }
    s_held = true;
    const hb_region_policy_t *pol = hb_region_policy(hb_region_current());
    s_chan = pol->chan_min;
    s_frames = s_incomplete = 0;
    s_first_ms = s_last_ms = 0;
    s_ndrones = s_more = 0;
    memset(s_drones, 0, sizeof s_drones);
    if (hb_hal_wifi_promiscuous("drone", true, frame_cb) != HB_OK) {
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the monitor interface, which would not go into promiscuous mode");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "drone");
        return HB_OK;
    }
    if (hb_hal_wifi_set_channel("drone", s_chan) != HB_OK) {
        hb_hal_wifi_promiscuous("drone", false, NULL);
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "the receiver channel, which would not move");
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "drone");
        return HB_OK;
    }
    s_refused = false;
    s_monitoring = true;
    return HB_OK;
}

static hb_result_t start(void) { return begin_watch(); }

static void stop(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous("drone", false, NULL);
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "drone");
    s_monitoring = false;
}

typedef enum { DR_REFUSED = 0, DR_EMPTY, DR_INCOMPLETE, DR_DRONES } dr_state_t;

static dr_state_t state_now(uint32_t t)
{
    if (s_refused || !s_monitoring) return DR_REFUSED;
    if (s_ndrones) return DR_DRONES;
    if (s_incomplete) return DR_INCOMPLETE;
    if (s_frames == 0 || (t - s_last_ms) >= DRONE_QUIET_S * 1000u) return DR_EMPTY;
    return DR_EMPTY;
}

static const char *state_name(dr_state_t s)
{
    return s == DR_REFUSED ? "DEGRADED" : s == DR_INCOMPLETE ? "INCOMPLETE" : s == DR_DRONES ? "DRONES" : "QUIET";
}

static void span_words(uint32_t ms, char *out, size_t cap)
{
    const unsigned long s = (unsigned long)(ms / 1000u);
    if (s < 60) snprintf(out, cap, "%lu s", s);
    else snprintf(out, cap, "%lu min", s / 60u);
}

/* The page's one sentence: what it heard, and what that does not mean. */
static void sentence(dr_state_t st, char *out, size_t cap)
{
    if (st == DR_REFUSED) {
        snprintf(out, cap, "%s", s_refusal[0] ? s_refusal : "the radio, which this page could not take");
        return;
    }
    char span[16];
    span_words(s_last_ms > s_first_ms ? s_last_ms - s_first_ms : 0, span, sizeof span);
    if (st == DR_DRONES) {
        snprintf(out, cap, "%u drone(s) broadcasting an ID in %s, none of them located by this page", (unsigned)s_ndrones, span);
        return;
    }
    if (st == DR_INCOMPLETE) {
        snprintf(out, cap, "advert seen, message incomplete - %u advert(s) in %s, none decoded in full",
                 (unsigned)s_incomplete, span);
        return;
    }
    if (s_frames == 0) {
        snprintf(out, cap, "heard no frame at all, no Remote ID yet - a drone that says nothing is invisible here");
        return;
    }
    snprintf(out, cap, "heard %u frame(s) in %s, no Remote ID among them - not the same as no drone",
             (unsigned)s_frames, span);
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    char sent[192], sub[96], val[24];
    const uint32_t t = now_ms();
    const dr_state_t st = state_now(t);
    sentence(st, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENCE > DRONE WATCH", "DRONE WATCH", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, s_ndrones ? HB_C_WARN : HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    for (size_t i = 0; i < s_ndrones; i++) {
        const drone_t *d = &s_drones[i];
        /* The ID type is the standard's own octet, named where the standard names it and drawn as a number where it
         * does not: a reader can tell a serial number from a session id, and neither is invented here. */
        const char *idword = hb_rid_id_type_name(d->id_type);
        char kind[24];
        if (idword) snprintf(kind, sizeof kind, "%s", idword);
        else snprintf(kind, sizeof kind, "id type %u", (unsigned)d->id_type);
        if (d->incomplete && !d->has_location) {
            snprintf(sub, sizeof sub, "%s, advert seen, message incomplete", kind);
        } else if (d->has_operator) {
            snprintf(sub, sizeof sub, "%s, operator position broadcast, seen %u time(s)", kind, (unsigned)d->sightings);
        } else {
            snprintf(sub, sizeof sub, "%s, no operator position, seen %u time(s)", kind, (unsigned)d->sightings);
        }
        snprintf(val, sizeof val, "~%u m", (unsigned)d->distance_m);
        hb_sheet_row_static(pg.body, d->has_id ? d->uas_id : "unnamed advert", sub, val,
                            d->has_operator ? HB_C_WARN : HB_C_TXT2, false);
    }
    if (s_more) {
        snprintf(val, sizeof val, "%u more", (unsigned)s_more);
        hb_sheet_row_static(pg.body, "Not shown", "the table holds what a body holds", val, HB_C_WARN, false);
    }
    if (!s_ndrones) {
        hb_sheet_row_static(pg.body, "Remote ID", "the ID a drone is required to broadcast", "none yet", HB_C_TXT2, false);
    }
    hb_sheet_row_static(pg.body, "Distance", "estimate from signal strength, 1 m at -59 dBm",
                        "estimate", HB_C_TXT2, false);
    hb_sheet_row_static(pg.body, "Coverage", "Remote ID, over Wi-Fi only; no BLE side in this build", "no optical", HB_C_TXT2, false);

    {
        const char *acts[1] = { hb_sheet_back_word() };
        const uint32_t cols[1] = { HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 1, df);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    page_fill();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    if (!s_poll) s_poll = lv_timer_create(poll_cb, 400, NULL);
    return s_page;
}

static const hb_app_t APP = {
    .id = "drone", .name = "Drone Watch", .summary = "Is that thing broadcasting an ID",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "eye",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_drone_register(void) { return hb_app_register(&APP); }
