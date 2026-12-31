#include "stubs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "hb_effect.h"
#include "hb_boottrust.h"
#include "hb_trust.h"
// Host-side backends for the renderer. Everything here replaces a service that
// needs FreeRTOS or a radio; the caption the renderer records with each frame says
// which values are synthetic, so the note travels with the picture and not in a
// document beside it.
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include "hb_types.h"
#include "hb_sys.h"
#include "hb_app.h"
#include "hb_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "hb_scope.h"
#include "hb_perm.h"
#include "hb_input_indev.h"
#include "hb_hal.h"
#include "hb_config.h"
#include "hb_hal.h"
#include "hb_evidence.h"
#include "hb_task.h"
#include "hb_display.h"
#include "hb_time.h"
#include "hb_crypto.h"

static hb_sys_state_t s_st;
static int s_cfg_motion = 1;

/* Q199 face 2: a host run has no boots, so there is no per-boot identity to report. The
 * payload prints boot_id=0, which is visibly not an identity, rather than a fixture number
 * that would read like one. */
/* Q280: hb_boot_id() is the real one from hb_sys.c, which returns 0 under HB_HOST_BUILD. */

/* Q280: hb_sys_state() is the real one from hb_sys.c now. The declared numbers this
 * harness used to invent are gone with it: the state is measured through the HAL, as
 * it is on the device. */
/* removed for Q280: the real hb_sys.c and hb_time.c compile now */
/* removed for Q280: the real hb_sys.c and hb_time.c compile now */

// ---- apps (real registry logic is in hb_app.c, compiled in) -----------------
// ---- permissions / config ---------------------------------------------------
/* hb_perm.c is not compiled into this build, so an ALLOW frame proves this mask and not the
 * product's permission rules. Recorded in docs/STUBS.md; the rules are exercised in the suites. */
static uint32_t s_perm = HB_PERM_STORAGE_R | HB_PERM_STORAGE_W | HB_PERM_NET_READ | HB_PERM_SYS_ADMIN;
void hb_perm_init(void) {}
uint32_t hb_perm_granted(void) { return s_perm; }
bool hb_perm_check(uint32_t m) { return (s_perm & m) == m; }
hb_result_t hb_perm_grant(uint32_t m) { s_perm |= m; return HB_OK; }
hb_result_t hb_perm_revoke(uint32_t m) { s_perm &= ~m; return HB_OK; }
void hb_perm_revoke_all(void) { s_perm = 0; }
const char *hb_perm_name(uint32_t b)
{
    switch (b) {
    case HB_PERM_STORAGE_R: return "Storage read";
    case HB_PERM_STORAGE_W: return "Storage write";
    case HB_PERM_NET_READ: return "Network read";
    /* N1: this table and hb_perm.c's had drifted, so the Settings page drew "?" for System admin and, once the
     * permission row was added, for Network config - a stub that answers a different name than the device turns a
     * frame into a picture of the stub. The names are hb_perm.c's, in the same order. */
    case HB_PERM_NET_CONFIG: return "Network config";
    case HB_PERM_HW_GPIO: return "GPIO";
    case HB_PERM_HW_NFC: return "NFC reader";
    case HB_PERM_RF_TX: return "Radio transmit";
    case HB_PERM_SYS_ADMIN: return "System admin";
    default: return "?";
    }
}
/* Q207 audit (docs/STUBS.md): the config stubs below DROP every write and return the default for
 * every read, so a screen that saves a setting and reads it back draws the default and looks
 * correct. That is a comparison turned into a constant. It is acceptable here only because the
 * harness renders screens and presses no buttons - but nothing a frame shows about a saved setting
 * is evidence about hb_config.c, and the test suites use a real store instead. */
/* Q212 closed: these dropped every write and returned the default for every read, so a screen that saved a
 * setting and read it back drew the default and looked correct. A table now - the same shape as the
 * test stub - so the harness can show a saved value. What observes the failure: a scene that sets a
 * value and re-reads it renders the value it set. */
#define STUB_CFG_SLOTS 24
/* 2048 for the same reason as the suite's stub: a PEM header plus one line is already longer than 64
 * bytes, so a 64-byte store could not hold a key and no frame could reach the trusted state. */
static struct { char k[48]; char v[2048]; bool used; } s_cfg[STUB_CFG_SLOTS];

static const char *cfg_lookup(const char *k)
{
    for (int i = 0; i < STUB_CFG_SLOTS; i++)
        if (s_cfg[i].used && strcmp(s_cfg[i].k, k) == 0) return s_cfg[i].v;
    return NULL;
}

static hb_result_t cfg_store(const char *k, const char *v)
{
    for (int i = 0; i < STUB_CFG_SLOTS; i++)
        if (s_cfg[i].used && strcmp(s_cfg[i].k, k) == 0) { snprintf(s_cfg[i].v, sizeof s_cfg[i].v, "%s", v); return HB_OK; }
    for (int i = 0; i < STUB_CFG_SLOTS; i++)
        if (!s_cfg[i].used) {
            snprintf(s_cfg[i].k, sizeof s_cfg[i].k, "%s", k);
            snprintf(s_cfg[i].v, sizeof s_cfg[i].v, "%s", v);
            s_cfg[i].used = true;
            return HB_OK;
        }
    return HB_ERR_NOMEM;
}

hb_result_t hb_config_init(void) { return HB_OK; }
bool hb_config_get_bool(const char *k, bool d)
{
    const char *v = cfg_lookup(k);
    return v ? (strcmp(v, "1") == 0) : d;
}
bool hb_config_ready(void)
{
    const char *nu = getenv("HB_CONFIG_UNREADABLE");
    return !(nu && nu[0] && strcmp(nu, "0") != 0);
}
int32_t hb_config_get_i32(const char *k, int32_t d) { if (!strcmp(k, "motion")) return s_cfg_motion; return d; }
hb_result_t hb_config_set_i32(const char *k, int32_t v) { if (!strcmp(k, "motion")) s_cfg_motion = v; return HB_OK; }
hb_result_t hb_config_set_bool(const char *k, bool v) { return cfg_store(k, v ? "1" : "0"); }
hb_result_t hb_config_get_str(const char *k, char *o, size_t n, const char *d)
{
    /* Q735: the harness can present a store that will not read, because the lock's unreadable state is a state a row
     * is about and a state nobody can frame is a state nobody has looked at. */
    /* A4: this fixture used to answer an error here even when given a default, which is not what the device's
     * hb_config_get_str does - with a default it answers HB_OK on every path, including the one where the store never
     * came up. So the frame could show the lock's unreadable state while the device could never reach it. The store's
     * readiness is now the question, and this answers it the way the device's own store does. */
    const char *nu = getenv("HB_CONFIG_UNREADABLE");
    if (nu && nu[0] && strcmp(nu, "0") != 0) { snprintf(o, n, "%s", d ? d : ""); return d ? HB_OK : HB_ERR_STATE; }
    const char *v = cfg_lookup(k);
    snprintf(o, n, "%s", v ? v : (d ? d : ""));
    return HB_OK;
}
hb_result_t hb_config_set_str(const char *k, const char *v) { return cfg_store(k, v ? v : ""); }
/* A counter that never moves is the "number that does not move when the input does" symptom: a
 * frame showing 0 writes proves nothing about how many writes happened. */
uint32_t hb_config_writes(void) { return 0; }

// The log ring is the real one: hb_log.c compiles on the host (it is in SRC_HB now),
// so the harness shows what the device would record instead of a second copy of
// the logic that can disagree with it.

// ---- FreeRTOS --------------------------------------------------------------
// The host build is one thread, so the log's mutex costs nothing and guards
// nothing. The ring itself is the device's own hb_log.c, not a copy of it.
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
int xSemaphoreTake(SemaphoreHandle_t m, uint32_t t) { (void)m; (void)t; return pdTRUE; }
int xSemaphoreGive(SemaphoreHandle_t m) { (void)m; return pdTRUE; }

/* The event queue is real now: hb_event.c links into the harness and the host queue holds the
 * items. Its stubs lived here only because the file could not be built on the host. */

// ---- evidence --------------------------------------------------------------
/* Q206 closed lived here. hb_evidence_write used to return HB_OK with a fake digest and write nothing, so
 * every claim about the record path made through the harness was a claim about this function: the
 * real writer refused every record at the chain step and nothing noticed for as long as the stub was
 * the only caller. The record path is covered by host/tests/test_evidence.c against a real card; a
 * rendered frame is not evidence about it.
 *
 * Q212 closed (stub audit): the count was a hard 2, so the mission screen's "Artifacts this session" showed
 * 2 whatever the card held. These are settable inputs now - the scene says what the card holds and
 * whether a write fails - and the count is derived from what the scene asked to write. What observes
 * the failure: app_mission renders the count and the last-save outcome, so a scene that sets a
 * failure sees the row change. */
static size_t s_ev_count;
static hb_result_t s_ev_write = HB_OK;
static char s_ev_digest[65] = "deadbeef";

void stub_evidence_set_count(size_t n) { s_ev_count = n; }
void stub_evidence_set_write_result(hb_result_t r) { s_ev_write = r; }
void stub_evidence_set_digest(const char *hex) { snprintf(s_ev_digest, sizeof s_ev_digest, "%s", hex ? hex : ""); }

hb_result_t hb_evidence_init(void) { return HB_OK; }
hb_result_t hb_evidence_case_begin(const char *a, const char *b) { (void)a; (void)b; return HB_OK; }
/* The trust path begins the case it records its first key into when none is open. The renderer has no card, so
 * the open succeeds and nothing is written: the harness is measuring what a page draws, not what a card keeps. */
hb_result_t hb_evidence_case_new(const char *name) { (void)name; return HB_OK; }
const char *hb_evidence_case(void)
{
    /* The harness hook for the other state the case can be in: HB_EVIDENCE_NOCASE=1 renders the pages as a device
     * that has never been told which case this is. */
    const char *none = getenv("HB_EVIDENCE_NOCASE");
    return none && none[0] == '1' ? "" : "CASE-0001";
}
/* The harness hook for the read-only state: HB_EVIDENCE_READONLY=1 renders the pages as a case whose chain does not
 * agree with itself looks. A state the product can be in and the harness cannot reach is a state no frame proves. */
bool hb_evidence_case_readonly(char *why, size_t wn)
{
    const char *on = getenv("HB_EVIDENCE_READONLY");
    const bool ro = on && on[0] == '1';
    if (why && wn) snprintf(why, wn, "%s", ro ? "the chain on the card is not the chain this device holds" : "");
    return ro;
}
/* Q483 closed: the probe reads back the body the page asked the writer to record. The bytes on a card are not what this
 * proves - test_evidence.c covers the writer - but the sentence the mission page puts into a record is the page's
 * own act, and a probe that greps the source instead would pass on a string the page no longer writes. */
static char s_ev_body[1024];
static char s_ev_name[64];
const char *stub_evidence_last_body(void) { return s_ev_body; }
const char *stub_evidence_last_name(void) { return s_ev_name; }

hb_result_t hb_evidence_write(const char *f, const void *d, size_t l, const char *s, char *o, size_t on)
{
    /* The real writer (hb_evidence.c) names the artifact from the digest of the bytes it is handed: the stem up to
     * its first dot, then "-<16 hex>.json". So two different records never share a name, and identical bytes are
     * one record rather than two. This stub used to echo the stem, which made a page that names its record
     * correctly look as though it named it twice - check_mission_note read the second press as overwriting the
     * first, and the page was right both times.
     *
     * What it models: the name, the digest it hands back, the count, and the refusal codes.
     * What it still does not: the case directory and metadata file on the card, the chain append, and the
     * already-recorded answer for identical bytes. */
    uint8_t dig[HB_SHA256_LEN];
    char hex[65];
    if (hb_sha256(d, l, dig) == HB_OK) {
        for (size_t i = 0; i < HB_SHA256_LEN; i++) snprintf(hex + i * 2, 3, "%02x", dig[i]);
    } else {
        hex[0] = 0;
    }
    {
        char stem[64];
        snprintf(stem, sizeof stem, "%s", f ? f : "");
        char *dot = strchr(stem, '.');
        if (dot) *dot = 0;
        snprintf(s_ev_name, sizeof s_ev_name, "%s-%.16s.json", stem, hex);
    }
    if (d && l) {
        const size_t n = l < sizeof s_ev_body - 1 ? l : sizeof s_ev_body - 1;
        memcpy(s_ev_body, d, n);
        s_ev_body[n] = 0;
    } else {
        s_ev_body[0] = 0;
    }
    (void)s;
    if (o && on) snprintf(o, on, "%s", hex[0] ? hex : s_ev_digest);
    if (s_ev_write != HB_OK) return s_ev_write;
    s_ev_count++;
    return HB_OK;
}
size_t hb_evidence_count(void) { return s_ev_count; }

/* Q652 part 3: the plain render links no evidence module at all, so the seal question is answered here the way the
 * provisioned fixture answers it - a board that has been through a station. The crypto render links the real
 * hb_evidence.c and gets the real answer, which is what the unprovisioned frames are drawn from. */
/* Q13: the frame answers what the device answers - a provisioned board seals and an unprovisioned one does not -
 * instead of a constant, so the unprovisioned fixture draws the sentence and the provisioned frames stay as they
 * were. The trust state is the fixture's own, the same one the mission page's trust row reads. */
bool hb_evidence_sealing(void) { return hb_trust_state() == HB_TRUST_TRUSTED; }

// ---- tasks (no scheduler on the host) --------------------------------------
/* Q212 closed: this returned HB_ERR, so any app that starts a task rendered as failed - a state the device
 * does not reach. It returns what a device returns now, and a scene can ask for the failure. What
 * observes the failure: the app's own row. What it still cannot show: the task body never runs here,
 * so a frame that depends on the task having done something is a stub render and says so. */
static hb_result_t s_task_start = HB_OK;
void stub_task_set_start_result(hb_result_t r) { s_task_start = r; }
hb_result_t hb_task_start(hb_task_t *t, const char *n, void (*fn)(void *), void *a, uint32_t st, int pr)
{
    /* Q725: the body used to never run here, so a page that waits for its worker to finish waited for
     * ever - app_wifi sat in STOPPING and took no input, on the one page a person opens second. The
     * board runs the body once and calls the exit hook when it returns; this does the same, in order,
     * so the frame after a start is the frame after a finished task and not a page mid-flight. A scene
     * that asks for a failed start still gets one, and no body runs for it. */
    (void)st; (void)pr;
    if (!t || !fn) return HB_ERR_ARG;
    if (s_task_start != HB_OK) return s_task_start;
    if (t->running) return HB_ERR_STATE;
    memset(t->name, 0, sizeof(t->name));
    snprintf(t->name, sizeof(t->name), "%s", n ? n : "task");
    t->cancel = false;
    t->progress = 0;
    t->running = true;
    /* docs/GATE-LINE.md, item 13: the state is a page with a worker inside a scan that has not come back. Q725 made
     * this stub run the body to completion before the page is drawn - right for a page that waits for its worker,
     * and the reason no frame could be a frame of a scan in flight: a running task never existed at draw time.
     * HB_TASK_INFLIGHT is that state and only that state. The task is started and the body has not returned, which is
     * where a board's worker is for the eight seconds its scan takes; the exit hook is not called because the worker
     * has not exited. Nothing is skipped and no page flag is set from here: the page reads its own flags, so what the
     * frame shows is the product's path and not the harness's idea of it. */
    if (getenv("HB_TASK_INFLIGHT")) return HB_OK;
    fn(a);
    if (t->on_exit) t->on_exit(t, t->exit_ctx);
    hb_task_finish(t);
    return HB_OK;
}
void hb_task_cancel(hb_task_t *t) { (void)t; }
void hb_task_set_exit(hb_task_t *t, hb_task_exit_fn cb, void *ctx) { (void)t; (void)cb; (void)ctx; }
bool hb_task_should_stop(hb_task_t *t) { return t && t->cancel; }
void hb_task_finish(hb_task_t *t) { (void)t; }

// ---- display (the harness owns its own display; the UI still calls this) -----
void hb_display_attach_group(lv_group_t *g) { hb_input_indev_attach_group(g); }

// ---- input (Q460 closed): the harness's control surface ----------------------------
/* The HAL's poll is the device's. Here the keys a person would press come from HB_TYPE, one per poll, so a frame
 * can show a character that arrived through the same reader and the same indev the device uses, instead of a
 * field a fixture wrote into. A frame of a typed character is worth nothing if the typing went round the path
 * that was broken. */
#include "hb_hal_input_serial.h"

static const char *s_type;
static const char *s_serial_keys;   /* Q622: the serial reader's own feed, so the path proved is the serial path */
static size_t s_type_i;
static bool s_down;

#define RT_RING 512
static char s_rt[RT_RING];
static unsigned s_rt_head, s_rt_tail;
static bool s_rt_on, s_rt_down;
static bool s_rt_press, s_rt_press_edge;
static int s_rt_hold_ms, s_rt_hold_left;
static bool s_rt_uk, s_rt_uk_edge;

void hb_stub_rt_on(void) { s_rt_on = true; }

void hb_stub_rt_key(char c)
{
    const unsigned next = (s_rt_head + 1) % RT_RING;
    s_rt_on = true;
    if (next == s_rt_tail) return;   /* the ring is full: a lost key is lost, not overwritten */
    s_rt[s_rt_head] = c;
    s_rt_head = next;
}

void hb_stub_rt_press(bool down)
{
    if (down && !s_rt_press) s_rt_press_edge = true;
    s_rt_press = down;
    s_rt_on = true;
}

void hb_stub_rt_hold(int ms) { s_rt_hold_ms = ms; s_rt_hold_left = -1; s_rt_on = true; }

void hb_stub_rt_user_key(bool down)
{
    if (down && !s_rt_uk) s_rt_uk_edge = true;
    s_rt_uk = down;
    s_rt_on = true;
}

void hb_hal_input_init(void)
{
    s_type = getenv("HB_TYPE");
    s_type_i = 0;
    s_down = false;
    s_serial_keys = getenv("HB_SERIAL_KEYS");
    if (s_serial_keys && s_serial_keys[0]) {
        hb_hal_input_serial_init();
        hb_hal_input_serial_feed(s_serial_keys, strlen(s_serial_keys));
    }
}
/* The hold probe presses a key too, and it sets no HB_TYPE: input is present when the harness has been given
 * something to feed it, by typing or by holding. */
bool hb_hal_user_key_down(void)
{
    if (s_rt_uk) return true;
    const char *uk = getenv("HB_FAKE_USER_KEY");
    return uk && uk[0] && strcmp(uk, "0") != 0;
}

/* The alphabet, in one place: the environment's typing and the module's runtime feed send the same characters, so a
 * key means the same thing whichever of the two asked for it. */
static void stub_key_from_char(char c, hb_input_state_t *out)
{
    /* Q614: a detent. The encoder boards have no "next" key at all - their gesture is a turn - so a probe that can only
     * send keys can never ask an encoder board whether its page scrolls. '>' and '<' are one detent each way. */
    if (c == '>') { out->ticks = 1; return; }
    if (c == '<') { out->ticks = -1; return; }
    if (c == '\n' || c == '\r') out->key = HB_KEY_PRESS;
    else if (c == '\b') out->key = HB_KEY_BACK;
    else if (c == '\t') out->key = HB_KEY_NEXT;
    /* The other direction of the same key: a keypad board's PREV is a key of its own, and a probe that can only ask
     * for NEXT can walk a page's rows forward and never back. 0x01 rather than a printable character, so the alphabet
     * a typed frame uses stays exactly what a person could type. */
    else if (c == '\001') out->key = HB_KEY_PREV;
    else if (c == '\002') out->key = HB_KEY_LEFT;
    else if (c == '\003') out->key = HB_KEY_RIGHT;
    else { out->key = HB_KEY_CHAR; out->ch = c; }
    out->pressed = true;
    out->pressed_edge = true;
}

/* ---- the module build's input (sim/) ------------------------------------------
 * The environment is what a scene needs and what a page in a browser cannot do: a module has no HB_TYPE to set per
 * press. These are the same inputs with the value arriving at runtime, so the sim drives the firmware through the
 * board's reader and its indev, not through a path written for the sim. */
bool hb_hal_input_present(void)
{
    if (s_rt_on) return true;
    if (s_serial_keys && s_serial_keys[0]) return hb_hal_input_serial_present();
    return (s_type && s_type[0]) || getenv("HB_HOLD_PRESS_MS") != NULL;
}
void hb_hal_input_poll(hb_input_state_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    /* The board's own user key, pressed from the harness: HB_FAKE_USER_KEY=1 holds it down for
     * the whole run, HB_FAKE_USER_KEY_MS=<n> holds it for n milliseconds of harness time. The
     * key has no action yet - the sheet decides that - so what this makes possible is seeing
     * the press arrive at the reader, which is the thing that was missing when the pin was
     * named in the manifest and read by nothing. */
    {
        const char *uk = getenv("HB_FAKE_USER_KEY");
        if (uk && uk[0] && strcmp(uk, "0")) {
            static bool edge_done = false;
            out->user_key = true;
            if (!edge_done) { out->user_key_edge = true; edge_done = true; }
        }
    }
    if (s_rt_uk) {
        out->user_key = true;
        if (s_rt_uk_edge) { out->user_key_edge = true; s_rt_uk_edge = false; }
    }
    if (s_serial_keys && s_serial_keys[0]) { hb_hal_input_serial_poll(out); return; }
    /* N9: on the device a poll is an I2C read and takes real time, so the tick moves while it runs. HB_POLL_COST_MS
     * lets the harness say how long; without it the host poll is instant and the two indevs always agree on
     * the tick, which is the one condition under which the reader's cache cannot fail. */
    if (getenv("HB_POLL_COST_MS")) lv_tick_inc((uint32_t)atoi(getenv("HB_POLL_COST_MS")));
    /* HOLD probe: a press that stays down for HB_HOLD_PRESS_MS of harness time and then releases. The typing path
     * below presses for one poll and lets go, which cannot express a hold at all - and a gesture that needs a
     * sustained press is not testable with an input that never sustains one. */
    const char *hold_ms = getenv("HB_HOLD_PRESS_MS");
    if (hold_ms) {
        static int left = -1;
        const int total = atoi(hold_ms) / 10;
        if (left < 0) left = total;
        if (left > 0) {
            left--;
            out->key = HB_KEY_PRESS;
            out->pressed = true;
            out->pressed_edge = (left == total - 1);
            return;
        }
        return;     /* released: no key, nothing pressed */
    }
    if (s_rt_on) {
        if (s_rt_hold_ms > 0) {
            const int total = s_rt_hold_ms / 10;
            if (s_rt_hold_left < 0) s_rt_hold_left = total;
            if (s_rt_hold_left > 0) {
                s_rt_hold_left--;
                out->key = HB_KEY_PRESS;
                out->pressed = true;
                out->pressed_edge = (s_rt_hold_left == total - 1);
                return;
            }
            s_rt_hold_ms = 0;
            return;     /* released: the hold is over */
        }
        if (s_rt_press) {
            out->key = HB_KEY_PRESS;
            out->pressed = true;
            out->pressed_edge = s_rt_press_edge;
            s_rt_press_edge = false;
            return;
        }
        if (s_rt_down) { s_rt_down = false; out->released_edge = true; return; }
        if (s_rt_head != s_rt_tail) {
            const char c = s_rt[s_rt_tail];
            s_rt_tail = (s_rt_tail + 1) % RT_RING;
            s_rt_down = true;
            stub_key_from_char(c, out);
        }
        return;
    }
    if (!s_type) return;
    /* A key goes down and comes up: a surface that stays pressed for the whole word is one press as far as a widget
     * is concerned, and it typed one letter and stopped. */
    if (s_down) { s_down = false; out->released_edge = true; return; }
    if (s_type_i >= strlen(s_type)) return;
    const char c = s_type[s_type_i++];
    s_down = true;
    /* Q771 probe: the key this stub decided, printed where the decision is made rather than where the struct is still
     * empty. Host only, and it comes out when the row closes. */
    stub_key_from_char(c, out);
}

// ---- capture stats ----------------------------------------------------------
void hb_hal_wifi_capture_stats(uint32_t *frames, uint32_t *drops)
{
    if (frames) *frames = 0;
    if (drops) *drops = 0;
}

// ---- device lock (the harness has no config store) --------------------------
static bool s_fake_lock;
/* hb_lock_verify below answers true for any PIN, so an "unlocked" frame proves nothing about
 * hb_lock.c. The lock's own verification needs its own suite; until then this is a stub that
 * answers "fine" for the one question the screen exists to ask. */
#ifdef HB_REAL_LOCK
#include "hb_lock.h"
/* Q642: with the real hb_lock.c linked in, "the lock is up" means a device holding a PIN a person
 * could actually set. 1379 rather than 0000, because 0000 is the one PIN the broken pad could spell
 * and a test that opens the lock with it proves nothing about a pad that cannot move its cursor. */
void hb_lock_set_fake(bool on)
{
    /* The device logs "PIN set" when it takes one; the harness's rule is that a frame that logs is a
     * frame hiding something. This is setup, not the page, so the setup's own line is cleared and the
     * frame carries the lock and nothing else. */
    if (on) { (void)hb_lock_clear(); (void)hb_lock_set("1379"); hb_log_clear(); }
    else (void)hb_lock_clear();
}
#else
bool hb_lock_is_set(void) { return s_fake_lock; }
void hb_lock_set_fake(bool on) { s_fake_lock = on; }
bool hb_lock_verify(const char *pin) { (void)pin; return true; }
hb_result_t hb_lock_set(const char *pin) { (void)pin; s_fake_lock = true; return HB_OK; }
hb_result_t hb_lock_clear(void) { s_fake_lock = false; return HB_OK; }
uint8_t hb_lock_tries_left(void) { return 5; }
uint32_t hb_lock_wait_s(void) { return 0; }
const char *hb_lock_claim(void) { return "PIN locks this screen, not the flash"; }
#endif /* HB_REAL_LOCK */

// ---- management surface (no radio in the harness) ---------------------------
/* The token row only draws while the access point is up, and the host build has no radio, so the harness
 * sets the two facts the row reads - the same shape hb_lock_set_fake() has for the lock. */
static bool s_fake_ap;
static const char *s_fake_token = "----------------";
bool hb_netmgr_ap_running(void) { return s_fake_ap; }
void hb_netmgr_set_fake_ap(bool on, const char *token)
{
    s_fake_ap = on;
    if (token && token[0]) s_fake_token = token;
}
hb_result_t hb_netmgr_ap_start(void) { return HB_OK; }
void hb_netmgr_ap_stop(void) {}
const char *hb_netmgr_ap_ssid(void) { return "QAREEN-0000"; }
const char *hb_netmgr_ap_pass(void) { return "----------------"; }
const char *hb_netmgr_token(void) { return s_fake_token; }
bool hb_netmgr_xfer_enabled(void) { return false; }
hb_result_t hb_netmgr_set_xfer(bool on) { (void)on; return HB_OK; }
/* The AP and transfer effects are real bodies in hb_netmgr.c, which the harness
 * does not compile: it renders screens and never presses a button. */
hb_result_t hb_netmgr_effect_ap_on(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_ERR_NO_HW; }
hb_result_t hb_netmgr_effect_ap_off(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_on(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_off(void *ctx, hb_effect_proof_t *p) { (void)ctx; (void)p; return HB_OK; }
hb_result_t hb_web_start(void) { return HB_OK; }
void hb_web_stop(void) {}
bool hb_web_running(void) { return false; }
/* Q422 closed: the join state the page must be honest about. A device that has joined transmits, and the harness could
 * only ever render the listening state, so the sentence "nothing is transmitted" was the only one any frame proved.
 * HB_FAKE_JOINED=1 is the fixture for the other state; it says nothing about whether a join succeeds on a device. */
hb_result_t hb_netmgr_join(const char *ssid, const char *pass) { (void)ssid; (void)pass; return HB_ERR_NO_HW; }
hb_result_t hb_netmgr_join_bssid(const char *ssid, const char *pass, const uint8_t bssid[6])
{
    (void)ssid; (void)pass; (void)bssid;
    return HB_ERR_NO_HW;
}
hb_result_t hb_netmgr_forget(void) { return HB_OK; }
/* A5: HB_FAKE_JOINED is the fixture that makes "joined" a state the harness can draw. It carries the address, because
 * the page sweeps the /24 around it and a joined board with no address is a different state ("joined, but this build
 * has no address to sweep from"). "1" alone is kept for the older scenes that only asked whether a join had happened. */
static const char *fake_join(void)
{
    const char *j = getenv("HB_FAKE_JOINED");
    return (j && j[0] && strcmp(j, "0") != 0) ? j : NULL;
}
bool hb_netmgr_joined(void) { return fake_join() != NULL; }
const char *hb_netmgr_ip(void)
{
    const char *j = fake_join();
    if (!j) return "--";
    return strcmp(j, "1") == 0 ? "192.168.1.37" : j;
}

// The device half of the boot check reads the card. The harness has no card, so
// it reports the state a board flashed from source would have, and the recovery
// frames are driven by the explicit state the scene passes in.
#ifndef HB_HOST_CRYPTO
/* Q763: the crypto build links hb_boottrust_card.c, which answers both of these with the real check over the harness's
 * own card. The stub stays for every other build, where the plain harness must keep drawing an unprovisioned board. */
hb_boot_state_t hb_boot_trust_check(void) { return HB_BOOT_ABSENT; }
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn)
{
    if (why && wn) snprintf(why, wn, "%s", "no manifest on this device");
    return HB_BOOT_ABSENT;
}
#endif

// No network and no clock in the harness. The clock is unset, so a token that needs
// a wall window cannot install, which is what the product does on a device that has
// never had a disciplined clock. The token policy itself is covered by
// host/tests/test_token.c, not by a rendered frame.
/* removed for Q280: the real hb_sys.c and hb_time.c compile now */
/* removed for Q280: the real hb_sys.c and hb_time.c compile now */
/* "unset" is what a device that never synced reports; the harness used to say "stub", a value the
 * device can never write into a record (Q212 closed). */
/* removed for Q280: the real hb_sys.c and hb_time.c compile now */
#ifndef HB_HOST_CRYPTO
// The plain harness has no crypto stack, so no signature can verify and no token can
// install: a frame that showed an authorised scope here would be the harness inventing
// an authorisation. `make render-crypto` links the real verifier instead, so the ALLOW
// branch of a gated effect can be exercised with a token the device's own code accepts.
// That build is the only one where a token can install, and install_scope_token() says
// which verifier it used on its token line.
hb_result_t hb_crypto_verify_msg(const void *msg, size_t len, const uint8_t *sig,
                                 size_t siglen, uint32_t key_id)
{
    (void)msg; (void)len; (void)sig; (void)siglen; (void)key_id;
    return HB_ERR_MANIFEST_KEY;
}
#endif


/* Q586 closed: presence, as the harness's own state. The gate branches on it - a presence effect is allowed only when
 * the device can prove presence - so the harness has to be able to enter that state rather than be told the
 * answer: HB_PRESENCE=1 proves it, stub_presence_set() does the same from C, and the default is no presence,
 * which is what a device that nobody has unlocked has. */
static bool s_presence;
/* How long ago presence was proved. Presence that was proved once and reported for ever is not presence, so the
 * harness honours the device's window instead of answering a boolean: stub_presence_age_ms_set() moves the
 * verification into the past and the same call the device makes then answers false. A harness that ignored the
 * window would report a verification that stopped being true, which is the defect the gate exists to refuse. */
static uint32_t s_presence_age_ms;
void stub_presence_set(bool on) { s_presence = on; s_presence_age_ms = 0; }
void stub_presence_age_ms_set(uint32_t ms) { s_presence = true; s_presence_age_ms = ms; }
#ifndef HB_REAL_LOCK
void hb_lock_presence_note(void) { s_presence = true; s_presence_age_ms = 0; }
void hb_lock_presence_clear(void) { s_presence = false; s_presence_age_ms = 0; }
bool hb_lock_presence_proved(uint32_t window_ms)
{
    if (getenv("HB_PRESENCE") != NULL) return true;
    return s_presence && s_presence_age_ms <= window_ms;
}
#endif
