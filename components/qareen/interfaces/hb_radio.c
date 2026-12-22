#include "hb_hal.h"
#include "hb_gate.h"
#include "hb_effect.h"
#ifndef HB_HOST_BUILD
#include "esp_wifi.h"
#endif
#include "../src/core/hb_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <stdio.h>
#include <string.h>

// One arbiter for everything that needs the radio stack. It used to live inside
// the Wi-Fi driver, which was the wrong place: a sub-GHz read, an NFC poll and a
// 2.4 GHz scan can collide on a real board, and the arbitration is not a Wi-Fi
// concern.
//
// The rules are deliberately strict: one owner at a time, the same mode while
// held, and a nested acquire by the same owner is counted so a matching release
// cannot free a radio that is still in use. Every refusal is counted and logged
// with both owners, because "not found" on a screen with no explanation is how a
// shared-bus bug looks to a person.
//
// Q407 made the handle real. The owner used to be a string that decided ownership:
// "only the holder may release" was a rule about spelling, since any file that
// typed "defense" became the owner of record and could release the defense capture.
// A lease is granted here and is the only thing release accepts; the owner string
// stays for the screen and the log and no decision reads it. This is the first
// piece of the arbitration layer, not a fix to one refusal: the kill switch and the
// blind window both hang off the same handle.

#define HB_LEASE_SLOTS 8
#define HB_LEASE_HOLDER 16
#define HB_LEASE_REASON 24

typedef struct {
    bool live;
    uint32_t gen;
    uint32_t tag;
    char owner[HB_LEASE_HOLDER];
    hb_radio_mode_t mode;
} lease_slot_t;

typedef struct {
    bool used;
    hb_blind_window_t w;
} blind_slot_t;

static SemaphoreHandle_t s_lock;
static lease_slot_t s_slots[HB_LEASE_SLOTS];
static uint32_t s_gen = 1;
static uint32_t s_tag_next = 1;
static hb_radio_mode_t s_mode = HB_RADIO_IDLE;
static uint32_t s_refusals;
static uint32_t s_forgeries;
static bool s_killed;
static char s_kill_reason[HB_LEASE_REASON];

static bool s_cap_live;
/* A21: how many holders of the one promiscuous bit there are. A second acquire by the same owner used to succeed and
 * hand back the same lease, so either holder's release turned the bit off under the other - the lease identified the
 * grant, not the number of people standing on it. Not reachable today (no feature asks twice), and a nesting count is
 * the difference between "not reachable today" and "cannot happen". */
static uint8_t s_cap_depth;
static uint32_t s_cap_gen;
static uint32_t s_cap_tag;
static char s_cap_owner[HB_LEASE_HOLDER];
static uint32_t s_cap_refusals;
static uint32_t s_cap_forgeries;

static blind_slot_t s_blind[HB_BLIND_MAX];
static uint32_t s_blind_next;

/* The clock the windows are measured with. On the host the suite advances it, because
 * a suite that waits for wall time is a slow suite that proves nothing extra. */
#ifdef HB_HOST_BUILD
uint32_t hb_host_now_ms = 1000;
static uint32_t now_ms(void) { return hb_host_now_ms; }
#else
static uint32_t now_ms(void) { return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS); }
#endif

/* The driver, behind one seam. Before this, the three Wi-Fi calls sat inside `#ifndef HB_HOST_BUILD` along with
 * the functions that make them, so the gate that decides whether a caller may start the driver was the one rule in
 * the arbiter no host suite could reach - and it was the rule that was wrong (it compared owner names). The seam
 * keeps the decision on the host where a suite can hold it, and leaves the device calling esp_wifi exactly as it did.
 * hb_host_wifi_driver_calls counts the calls the seam made, so a suite can say "refused, and the driver was never
 * reached" rather than only "refused". */
#ifdef HB_HOST_BUILD
/* The host has no esp_err_t. Only the seam uses one, so the type lives with the seam. */
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_WIFI_STATE 0x103
uint32_t hb_host_wifi_driver_calls;
static esp_err_t drv_set_mode(int m) { (void)m; hb_host_wifi_driver_calls++; return ESP_OK; }
static esp_err_t drv_start(void) { hb_host_wifi_driver_calls++; return ESP_OK; }
static void drv_stop(void) { hb_host_wifi_driver_calls++; }
#else
static esp_err_t drv_set_mode(int m) { return esp_wifi_set_mode((wifi_mode_t)m); }
static esp_err_t drv_start(void) { return esp_wifi_start(); }
static void drv_stop(void) { esp_wifi_stop(); }
#endif

static void lock_init(void)
{
    if (!s_lock) s_lock = xSemaphoreCreateMutex();
}

/* Modes that only listen. A window is opened when one of these loses the radio,
 * because that is the interval in which it saw nothing and would otherwise report a
 * quiet network. Nothing in the tree transmits yet, so no mode is a transmitter;
 * when the first one arrives it is named here and the window opens for it. */
static bool mode_receives(hb_radio_mode_t m)
{
    switch (m) {
    case HB_RADIO_MONITOR:
    case HB_RADIO_SCAN:
    case HB_RADIO_BLE:
    case HB_RADIO_NFC:
    case HB_RADIO_SUBGHZ:
    case HB_RADIO_IR:
    case HB_RADIO_WIFI:
        return true;
    default:
        return false;
    }
}

/* Caller holds the lock. */
static void blind_open(const char *holder, hb_radio_mode_t mode, const char *reason)
{
    if (!mode_receives(mode)) return;
    blind_slot_t *b = &s_blind[s_blind_next % HB_BLIND_MAX];
    s_blind_next++;
    memset(b, 0, sizeof *b);
    b->used = true;
    b->w.start_ms = now_ms();
    b->w.mode = mode;
    snprintf(b->w.holder, sizeof b->w.holder, "%s", holder && holder[0] ? holder : "-");
    snprintf(b->w.reason, sizeof b->w.reason, "%s", reason && reason[0] ? reason : "-");
}

/* Caller holds the lock. Closes every open window: the radio is back with a receive
 * holder, or free, and either way the gap is over. */
static void blind_close_all(void)
{
    const uint32_t t = now_ms();
    for (uint32_t i = 0; i < HB_BLIND_MAX; i++) {
        if (s_blind[i].used && s_blind[i].w.end_ms == 0) {
            s_blind[i].w.end_ms = t;
            s_blind[i].w.unknown_end = false;
        }
    }
}

/* Caller holds the lock. */
static lease_slot_t *first_live(void)
{
    for (uint32_t i = 0; i < HB_LEASE_SLOTS; i++)
        if (s_slots[i].live) return &s_slots[i];
    return NULL;
}

/* Caller holds the lock. */
static int live_count(void)
{
    int n = 0;
    for (uint32_t i = 0; i < HB_LEASE_SLOTS; i++)
        if (s_slots[i].live) n++;
    return n;
}

/* Caller holds the lock. */
static lease_slot_t *free_slot(void)
{
    for (uint32_t i = 0; i < HB_LEASE_SLOTS; i++)
        if (!s_slots[i].live) return &s_slots[i];
    return NULL;
}

static const char *s_last_refusal;
static hb_gate_decision_t s_last_refusal_decision = HB_GATE_ALLOW;

const char *hb_hal_radio_refusal(void) { return s_last_refusal; }
int hb_hal_radio_refusal_decision(void) { return (int)s_last_refusal_decision; }

hb_result_t hb_hal_radio_acquire(const char *owner, hb_radio_mode_t mode, hb_effect_t effect,
                                 uint32_t target_ip_be, hb_lease_t *out)
{
    if (!owner || !owner[0] || !out) return HB_ERR_ARG;
    *out = HB_LEASE_NONE;
    /* Q417/Q447: every effect is decided where the radio is taken. A refusal ends it here, so nothing runs
     * on a radio the gate did not allow, and the record is written by the gate rather than by this file.
     *
     * Q447: a receive is offered the passive class. It names no target and nothing is acted on, so the scope
     * has nothing to judge - a CIDR cannot describe listening - and requiring one stopped the five apps on
     * every device that had not been re-provisioned. The gate allows that class with no token and records
     * the decision. This file used to skip the gate for a receive and write the record itself, which meant
     * an app could take a radio on a device whose image the manifest disowns, and no decision existed to
     * read afterwards. */
    {
        const hb_authority_t offered =
            (effect == HB_EFFECT_RADIO_RX) ? HB_AUTH_PASSIVE : HB_AUTH_SCOPE_TOKEN;
        const hb_gate_decision_t d = hb_gate_check_target(effect, target_ip_be, offered);
        s_last_refusal = (d != HB_GATE_ALLOW) ? hb_gate_decision_name(d) : NULL;
        s_last_refusal_decision = d;
        if (d != HB_GATE_ALLOW) {
            s_refusals++;
            HB_LOGW("radio", "%s refused: %s", owner, hb_gate_decision_name(d));
            return HB_ERR_PERM;
        }
    }
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return HB_ERR_BUSY;

    hb_result_t r = HB_OK;
    lease_slot_t *held = first_live();
    if (s_killed) {
        s_refusals++;
        HB_LOGW("radio", "%s refused: the radio is killed (%s)", owner,
                s_kill_reason[0] ? s_kill_reason : "-");
        r = HB_ERR_BUSY;
    } else if (held && (strcmp(held->owner, owner) != 0 || held->mode != mode)) {
        s_refusals++;
        HB_LOGW("radio", "%s wants mode %d, held by %s in mode %d", owner, (int)mode, held->owner,
                (int)held->mode);
        r = HB_ERR_BUSY;
    } else {
        lease_slot_t *slot = free_slot();
        if (!slot) {
            s_refusals++;
            HB_LOGW("radio", "%s: no lease slot left", owner);
            r = HB_ERR_BUSY;
        } else {
            if (!held) {
                /* The radio was free. A receive holder taking it closes any gap. */
                blind_close_all();
            }
            slot->live = true;
            slot->gen = s_gen;
            slot->tag = s_tag_next++;
            snprintf(slot->owner, sizeof slot->owner, "%s", owner);
            slot->mode = mode;
            s_mode = mode;
            out->gen = slot->gen;
            out->slot = (uint16_t)(slot - s_slots);
            out->tag = (uint16_t)(slot->tag & 0xFFFFu);
        }
    }
    xSemaphoreGive(s_lock);
    return r;
}

hb_result_t hb_hal_radio_release(const hb_lease_t *lease)
{
    if (!lease) return HB_ERR_ARG;
    lock_init();
    /* A release that gives up silently is permanent and invisible: the radio stays
     * held by a caller that has already gone, every later acquire is refused with
     * the name of a feature that is not running, and only a reboot clears it. One
     * retry, then say so and hand the failure back (Q87). */
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
            HB_LOGE("radio", "release: lock busy, radio stays held by %s",
                    s_slots[0].live ? s_slots[0].owner : "-");
            return HB_ERR_BUSY;
        }
    }
    hb_result_t r = HB_OK;
    lease_slot_t *hit = NULL;
    if (lease->slot < HB_LEASE_SLOTS) {
        lease_slot_t *s = &s_slots[lease->slot];
        if (s->live && s->gen == lease->gen && (uint16_t)(s->tag & 0xFFFFu) == lease->tag) hit = s;
    }
    if (!hit) {
        /* Either the lease is spent, or it was never granted here. Both are the same
         * answer to the caller and a different fact for the page, so both counters
         * move and the log says which. */
        s_forgeries++;
        HB_LOGW("radio", "a release presented a lease this arbiter did not grant (gen %lu slot %u tag %u); "
                         "held by %s",
                (unsigned long)lease->gen, (unsigned)lease->slot, (unsigned)lease->tag,
                first_live() ? first_live()->owner : "-");
        r = HB_ERR_BUSY;
    } else {
        hit->live = false;
        if (live_count() == 0) {
            s_mode = HB_RADIO_IDLE;
            blind_close_all();
        }
    }
    xSemaphoreGive(s_lock);
    return r;
}

/* Caller holds the lock. Every lease this owner holds goes back, and the answer is how many did. A holder can
 * hold more than one - a join made while the access point is up nests a second slot for the same owner and mode
 * - and a stop that spent only the first left the rest with no caller left to release them (audit item 3). */
static uint32_t release_owner_locked(const char *owner)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < HB_LEASE_SLOTS; i++) {
        if (!s_slots[i].live || strcmp(s_slots[i].owner, owner) != 0) continue;
        s_slots[i].live = false;
        n++;
    }
    if (n && live_count() == 0) {
        s_mode = HB_RADIO_IDLE;
        blind_close_all();
    }
    return n;
}

uint32_t hb_hal_radio_release_owner(const char *owner)
{
    if (!owner || !owner[0]) return 0;
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
            HB_LOGE("radio", "release: lock busy, %s keeps every lease it holds", owner);
            return 0;
        }
    }
    const uint32_t n = release_owner_locked(owner);
    xSemaphoreGive(s_lock);
    if (n) HB_LOGI("radio", "%s gave back %lu lease%s", owner, (unsigned long)n, n == 1 ? "" : "s");
    return n;
}

/* The way back for a lease nobody can give back: the worker that took it is gone, so the slot would hold the
 * radio until a reboot, and the next run of the same app would nest a second slot on top of it and succeed -
 * which is exactly how a leaked slot stays hidden until all eight are gone (the audit's reclaimer). Counted
 * apart from a release, because the holder did not release it, and apart from a forgery, because nothing was
 * presented that this arbiter did not grant. */
uint32_t hb_hal_radio_reclaim(const char *owner, const char *why)
{
    if (!owner || !owner[0]) return 0;
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
            HB_LOGE("radio", "reclaim: lock busy, %s keeps the leases it holds", owner);
            return 0;
        }
    }
    const uint32_t n = release_owner_locked(owner);
    xSemaphoreGive(s_lock);
    if (n) {
        HB_LOGW("radio", "%s held %lu lease%s nothing could give back (%s): reclaimed",
                owner, (unsigned long)n, n == 1 ? "" : "s", why && why[0] ? why : "-");
    }
    return n;
}

hb_result_t hb_hal_radio_give_back(hb_lease_t *lease, bool *held, const char *who)
{
    if (!lease || !held) return HB_ERR_ARG;
    const hb_result_t r = hb_hal_radio_release(lease);
    if (r == HB_OK) {
        *held = false;
        return HB_OK;
    }
    /* The arbiter would not take it back, so the radio is still held and the app has to keep saying so. The old
     * shape cleared the app's flag whatever the answer was, which is the one place a stuck lease could have been
     * noticed and was not (audit item 4). */
    *held = true;
    HB_LOGE("radio", "%s could not give the radio back (%s): it stays held",
            who && who[0] ? who : "?", hb_result_name(r));
    return r;
}

void hb_hal_radio_kill(const char *reason)
{
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
            HB_LOGE("radio", "kill could not take the lock; the radio is NOT killed");
            return;
        }
    }
    lease_slot_t *held = first_live();
    if (held) blind_open(held->owner, held->mode, reason);
    if (s_cap_live) blind_open(s_cap_owner, HB_RADIO_MONITOR, reason);
    for (uint32_t i = 0; i < HB_LEASE_SLOTS; i++) s_slots[i].live = false;
    s_cap_live = false;
    s_cap_depth = 0;
    s_mode = HB_RADIO_IDLE;
    s_killed = true;
    s_gen++;
    snprintf(s_kill_reason, sizeof s_kill_reason, "%s", reason && reason[0] ? reason : "-");
    HB_LOGW("radio", "killed: %s", s_kill_reason);
    xSemaphoreGive(s_lock);
}

void hb_hal_radio_rearm(void)
{
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return;
    if (s_killed) HB_LOGI("radio", "rearmed after: %s", s_kill_reason);
    s_killed = false;
    s_kill_reason[0] = 0;
    xSemaphoreGive(s_lock);
}

bool hb_hal_radio_killed(void) { return s_killed; }
const char *hb_hal_radio_kill_reason(void) { return s_kill_reason; }
uint32_t hb_hal_radio_forgeries(void) { return s_forgeries; }
uint32_t hb_hal_capture_forgeries(void) { return s_cap_forgeries; }

uint32_t hb_hal_radio_blind_count(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < HB_BLIND_MAX; i++)
        if (s_blind[i].used) n++;
    return n;
}

bool hb_hal_radio_blind_get(uint32_t i, hb_blind_window_t *out)
{
    if (!out) return false;
    uint32_t n = 0;
    for (uint32_t k = 0; k < HB_BLIND_MAX; k++) {
        if (!s_blind[k].used) continue;
        if (n == i) { *out = s_blind[k].w; return true; }
        n++;
    }
    return false;
}

void hb_hal_radio_blind_boot_close(uint32_t now)
{
    for (uint32_t i = 0; i < HB_BLIND_MAX; i++) {
        if (s_blind[i].used && s_blind[i].w.end_ms == 0) {
            s_blind[i].w.end_ms = now ? now : now_ms();
            s_blind[i].w.unknown_end = true;
        }
    }
}

/* Capture: the one promiscuous bit, owned by a lease for the same reason the radio is. */
hb_result_t hb_hal_capture_acquire(const char *owner, hb_lease_t *out)
{
    if (!owner || !owner[0] || !out || strlen(owner) >= sizeof s_cap_owner)
        return HB_ERR_ARG;   /* a truncated name collides with its prefix twin */
    *out = HB_LEASE_NONE;
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return HB_ERR_BUSY;
    hb_result_t r = HB_OK;
    if (s_killed) {
        s_cap_refusals++;
        HB_LOGW("radio", "%s wants capture: the radio is killed", owner);
        r = HB_ERR_BUSY;
    } else if (s_cap_live && strcmp(s_cap_owner, owner) != 0) {
        s_cap_refusals++;
        HB_LOGW("radio", "%s wants capture, held by %s", owner, s_cap_owner);
        r = HB_ERR_BUSY;
    } else if (!s_cap_live) {
        s_cap_live = true;
        s_cap_depth = 1;
        s_cap_gen = s_gen;
        s_cap_tag = s_tag_next++;
        snprintf(s_cap_owner, sizeof s_cap_owner, "%s", owner);
        out->gen = s_cap_gen;
        out->slot = 0;
        out->tag = (uint16_t)(s_cap_tag & 0xFFFFu);
    } else {
        /* A21: the same owner asking again is a second holder of the same bit. The lease is the same lease - there is
         * one bit - and the depth is what remembers that two holders exist, so the first release cannot free it. */
        if (s_cap_depth < 255) s_cap_depth++;
        out->gen = s_cap_gen;
        out->slot = 0;
        out->tag = (uint16_t)(s_cap_tag & 0xFFFFu);
    }
    xSemaphoreGive(s_lock);
    return r;
}

hb_result_t hb_hal_capture_release(const hb_lease_t *lease)
{
    if (!lease) return HB_ERR_ARG;
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
        if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) {
            HB_LOGE("radio", "release capture: lock busy");
            return HB_ERR_BUSY;
        }
    }
    hb_result_t r = HB_OK;
    if (!s_cap_live || s_cap_gen != lease->gen || (uint16_t)(s_cap_tag & 0xFFFFu) != lease->tag) {
        s_cap_forgeries++;
        HB_LOGW("radio", "a capture release presented a lease this arbiter did not grant; held by %s",
                s_cap_live ? s_cap_owner : "-");
        r = HB_ERR_BUSY;
    } else if (s_cap_depth > 1) {
        /* A21: one holder let go and another is still holding. */
        s_cap_depth--;
    } else {
        s_cap_live = false;
        s_cap_depth = 0;
        s_cap_owner[0] = 0;
    }
    xSemaphoreGive(s_lock);
    return r;
}

bool hb_hal_capture_lease_live(const hb_lease_t *lease)
{
    return lease && s_cap_live && s_cap_gen == lease->gen &&
           (uint16_t)(s_cap_tag & 0xFFFFu) == lease->tag;
}

const char *hb_hal_capture_owner(void) { return s_cap_owner; }
uint32_t hb_hal_capture_refusals(void) { return s_cap_refusals; }

hb_radio_mode_t hb_hal_radio_mode(void) { return s_mode; }
const char *hb_hal_radio_owner(void)
{
    const lease_slot_t *h = first_live();
    return h ? h->owner : "";
}
uint32_t hb_hal_radio_refusals(void) { return s_refusals; }

/* The Wi-Fi driver's mode, start and stop belong to the arbiter, not to whoever
 * wants the radio. hb_netmgr used to call esp_wifi_set_mode/start/stop directly,
 * so joining a network from the console or the Wi-Fi page changed the mode under
 * a defense capture that still believed it owned the radio, and later scans were
 * told "radio busy: defense" by an arbiter that had never heard of the join (N2).
 * The mode change takes ownership when the radio is free and refuses when it is
 * not. Start and stop take a lease, not an owner name: see lease_live(). */
/* A lease, not an owner name. owner_holds() compared the live slot's owner string with the string it was given, so
 * any caller that passed the right name started Wi-Fi without holding anything - a code check the owner said could be
 * stepped over, standing where he asked for a handle that cannot be ("a hardware handle on the radio before any radio
 * command opens"). This is the check release already makes: the slot is live, the generation matches and the tag
 * matches, so a lease that was spent, forged or never granted here does not open the driver. The owner name stays for
 * the log line, read from the slot the lease names rather than from the caller's word. */
static bool lease_live(const hb_lease_t *lease, lease_slot_t **out)
{
    if (!lease || lease->slot >= HB_LEASE_SLOTS) return false;
    lease_slot_t *s = &s_slots[lease->slot];
    if (!s->live || s->gen != lease->gen || (uint16_t)(s->tag & 0xFFFFu) != lease->tag) return false;
    if (out) *out = s;
    return true;
}

hb_result_t hb_hal_radio_wifi_mode(const char *owner, hb_effect_t effect, int wifi_mode, hb_lease_t *out)
{
    if (!owner || !out) return HB_ERR_ARG;
    *out = HB_LEASE_NONE;
    hb_lease_t lease;
    /* A Wi-Fi mode change is a transmit, not a receive. STA associates - it sends
     * authentication and association frames - and an AP beacons; only the monitor
     * path listens. This asked for HB_EFFECT_RADIO_RX with the passive authority, so
     * the chain recorded a page-driven Join as "radio_receive / passive" while the
     * same join typed at the console was gated as a console write: the record said
     * the opposite of what the radio did, which is the defect this project exists to
     * not have. The gate is asked with the effect the call actually has, inside the
     * arbiter, before any lease is handed out. */
    /* The effect is the one the caller named. It used to be HB_EFFECT_RADIO_TX for every mode change, which
     * mapped to C13 and C13 refuses unconditionally - so Join, the management AP and the file transfer page
     * were all dead, and the page told the operator to install a token that cannot change a register
     * refusal. A join and an access point are not transmissions; they have their own rows now. */
    const hb_result_t a = hb_hal_radio_acquire(owner, HB_RADIO_WIFI, effect, 0, &lease);
    if (a != HB_OK) return a;
    if (drv_set_mode(wifi_mode) != ESP_OK) {
        hb_hal_radio_release(&lease);
        return HB_ERR;
    }
    *out = lease;
    return HB_OK;
}

hb_result_t hb_hal_radio_wifi_start(const hb_lease_t *lease)
{
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return HB_ERR_BUSY;
    lease_slot_t *held = NULL;
    const bool ours = lease_live(lease, &held);
    if (!ours) {
        s_refusals++;
        const lease_slot_t *h = first_live();
        HB_LOGW("radio", "start refused: the lease presented is not one this arbiter holds live (radio held by %s)",
                h ? h->owner : "nobody");
        xSemaphoreGive(s_lock);
        return HB_ERR_BUSY;
    }
    HB_LOGI("radio", "wifi start for %s", held->owner);
    xSemaphoreGive(s_lock);
    /* Already started is not a failure: the HAL brings the driver up at boot. */
    const esp_err_t st = drv_start();
    return (st == ESP_OK || st == ESP_ERR_WIFI_STATE) ? HB_OK : HB_ERR;
}

hb_result_t hb_hal_radio_wifi_stop(const hb_lease_t *lease)
{
    lock_init();
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(50)) != pdTRUE) return HB_ERR_BUSY;
    lease_slot_t *held = NULL;
    const bool ours = lease_live(lease, &held);
    if (!ours) {
        s_refusals++;
        const lease_slot_t *h = first_live();
        HB_LOGW("radio", "stop refused: the lease presented is not one this arbiter holds live (radio held by %s)",
                h ? h->owner : "nobody");
        xSemaphoreGive(s_lock);
        return HB_ERR_BUSY;
    }
    HB_LOGI("radio", "wifi stop for %s", held->owner);
    xSemaphoreGive(s_lock);
    drv_stop();
    /* The driver stops here and the leases are the holder's own bookkeeping, given back with
     * hb_hal_radio_release_owner(). This function used to guess: it released the first live slot, on the premise
     * that the holder was the only live lease by construction - which a join made while the access point was up
     * made false, and the second slot was then left with no caller able to release it (audit item 3). */
    return HB_OK;
}
