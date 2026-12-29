#include "hb_app.h"
#include "hb_gate.h"
#include <string.h>
#include <stdio.h>
#include "hb_log.h"
#include "hb_perm.h"
#include "hb_scope.h"
#include "esp_timer.h"
#include "hb_evidence.h"
#include "hb_event.h"
#include "hb_sys.h"
#include "hb_time.h"

typedef struct {
    const hb_app_t *app;
    hb_app_state_t state;
    bool armed;
    uint8_t crashes;
} slot_t;

static slot_t s_slots[HB_MAX_APPS];
static size_t s_count;
static char s_refusal[96];   /* Q364 closed: the last start refusal, for the page */
static char s_fg[HB_ID_LEN];
static uint32_t s_crashes;

hb_result_t hb_app_register(const hb_app_t *app)
{
    /* The 18 Dec audit, item 19: a duplicate id and a full table both answered out of memory, and the sentence said
     * so. They are different faults with different repairs - one is a registration written twice, the other is a
     * build with more apps than the table holds - so a duplicate is wrong state. */
    if (!app || !app->id) return HB_ERR_ARG;
    /* The duplicate is looked for first, on purpose: a full table is where the old order sent a duplicate to the
     * out-of-memory branch, so the one case that names the defect is the one a capacity check ahead of it hides. */
    for (size_t i = 0; i < s_count; i++)
        if (strcmp(s_slots[i].app->id, app->id) == 0) return HB_ERR_STATE;
    if (s_count >= HB_MAX_APPS) return HB_ERR_NOMEM;
    s_slots[s_count++] = (slot_t){ .app = app, .state = HB_APP_STOPPED };
    return HB_OK;
}

size_t hb_app_count(void) { return s_count; }

const hb_app_t *hb_app_at(size_t i) { return i < s_count ? s_slots[i].app : NULL; }

static slot_t *find_slot(const char *id)
{
    if (!id) return NULL;
    for (size_t i = 0; i < s_count; i++)
        if (strcmp(s_slots[i].app->id, id) == 0) return &s_slots[i];
    return NULL;
}

const hb_app_t *hb_app_find(const char *id)
{
    slot_t *s = find_slot(id);
    return s ? s->app : NULL;
}

hb_result_t hb_app_arm(const char *id)
{
    slot_t *s = find_slot(id);
    if (!s) return HB_ERR_ARG;
    s->armed = true;
    HB_LOGW("app", "%s armed by operator", id);
    return HB_OK;
}

bool hb_app_is_armed(const char *id)
{
    slot_t *s = find_slot(id);
    return s && s->armed;
}

hb_result_t hb_app_launch(const char *id)
{
    slot_t *s = find_slot(id);
    if (!s) return HB_ERR_ARG;
    /* Already running is not a launch. Returning HB_OK made the caller believe it
     * had launched an app it never started, and it then cleaned the workspace and
     * called view() again - a second copy of every widget and a second timer, the
     * first writing into freed memory (Q61 closed). HB_ERR_STATE says what happened. */
    if (s->state == HB_APP_RUNNING) return HB_ERR_STATE;

    if (!hb_perm_check(s->app->perms)) {
        HB_LOGW("app", "%s denied: permissions 0x%08x not granted", id, (unsigned)s->app->perms);
        hb_event_publish_simple(HB_EV_PERM_DENIED, (uint32_t)s->app->perms, 0);
        return HB_ERR_PERM;
    }
    // The launch path asks the one gate rather than reading the scope itself.
    // Two checks in two places drift, and the drift is always permissive.
    if (s->app->needs_scope) {
        const hb_gate_decision_t g = hb_gate_check(HB_EFFECT_SCOPED_APP, HB_AUTH_SCOPE_TOKEN);
        if (g != HB_GATE_ALLOW) {
            HB_LOGW("app", "%s denied: %s", id, hb_gate_decision_name(g));
            /* Q193: three refusals, three codes. A card that cannot take the record is not
             * a permissions problem, and telling the operator to grant permissions for it
             * sends them to a screen that cannot fix it. Q200: the same fault for the other
             * four - the gate answers six refusals for a launch and everything that was not
             * SCOPE or UNRECORDED came back as HB_ERR_PERM, whose sentence is about granting
             * a permission that none of them is asking for. */
            switch (g) {
            case HB_GATE_REFUSED_SCOPE:            return HB_ERR_SCOPE;
            case HB_GATE_REFUSED_UNRECORDED:       return HB_ERR_UNRECORDED;
            case HB_GATE_REFUSED_REGISTER:         return HB_ERR_REGISTER;
            case HB_GATE_REFUSED_IMAGE:            return HB_ERR_IMAGE;
            case HB_GATE_REFUSED_IMAGE_UNVERIFIED: return HB_ERR_IMAGE_UNVERIFIED;
            case HB_GATE_REFUSED_TOKEN:            return HB_ERR_TOKEN;
            case HB_GATE_REFUSED_PERM:             return HB_ERR_PERM;
            default:
                /* Not a refusal this build knows. The caller still refuses to start, and the
                 * screen says it cannot start rather than naming a cause it has not got. */
                return HB_ERR;
            }
        }
    }
    if (s->app->needs_confirm && !s->armed) {
        // Its own code: an unarmed app is not a permissions problem, and saying
        // so sends the operator to a screen that will not fix it.
        HB_LOGW("app", "%s denied: not armed", id);
        return HB_ERR_STATE;
    }
    /* The 18 Dec audit, item 15: this cleared the confirmation before the start hook ran, so a launch the hook then
     * refused (a busy radio, a page that would not open) spent an arm for a run that never happened, and the operator
     * had to arm again for the same attempt. The arm is spent by a run, and a run begins when the hook returns HB_OK;
     * the clear is below it. Which failures keep the arm, and which spend it, is the whole of the rule:
     *   keep  - a gate, permission or unarmed refusal above (they return before this line), and a start hook that
     *           returned anything but HB_OK, because the operator is still standing there and nothing started;
     *   spend - a launch that started (below), hb_app_stop(), and hb_app_disarm_all(), which is the session ending. */

    // An action that names a target or needs arming is only reachable with a recorded authorisation. The scope, the
    // app and the confirmation go into the evidence trail before the app starts, so there is no such launch without a
    // record behind it. This asked for the app's category until 2026-12-29, when OFFENSIVE stopped being a category: the
    // question the record answers is whether the app acts on something, and the app already declares that in two flags.
    // The one app that changes is Missions, which requires neither and is the page that installs the token - its own act
    // is recorded by the gate as the effect it is, and a launch record for the page that issues authorisations was a
    // record of nothing acted on.
    if (s->app->needs_scope || s->app->needs_confirm) {
        const hb_scope_t *sc = hb_scope_current();
        /* Q204: at the declared maxima the payload is 192 characters plus a NUL, and this
         * buffer was 192 bytes, so the size check below refused a launch that was valid. */
        char rec[320], sha[65];
        // The token id, not a yes/no: the record has to say who authorised this
        // launch, and the id is what a client's case file is checked against.
        /* Q191: this payload carried no clock, so two launches of the same app in the same
         * scope were byte-identical - the second one hit the duplicate path and (when that
         * returned HB_OK) started with no record of its own. The launch now carries the
         * monotonic millisecond, the same clock the effect and gate records use. */
        /* Q199 face 2: launch_ms is monotonic and restarts near zero at every boot, so the
         * duplicate window was narrowed to "same monotonic millisecond, different boot" and
         * never closed. boot_id closes it. time_unix is here as well so a reader of the record
         * does not have to open the metadata beside it; it is not what makes two launches
         * distinct, because an undisciplined clock reads the same value every boot, and
         * time_source says whether to trust it. */
        const int need = snprintf(rec, sizeof(rec),
                 "app=%s scope=%s token=%s operator=%s confirmed=%d boot_id=%08lx "
                 "launch_ms=%llu time_unix=%ld time_source=%s",
                 id,
                 (sc && sc->cidr[0]) ? sc->cidr : "none",
                 (sc && sc->token_installed) ? sc->token_id : "none",
                 (sc && sc->token_installed) ? sc->operator_name : "-",
                 hb_scope_confirmed() ? 1 : 0,
                 (unsigned long)hb_boot_id(),
                 (unsigned long long)(esp_timer_get_time() / 1000),
                 (long)hb_time_unix(), hb_time_source_str());
        /* snprintf truncates in silence, and a truncated payload is a payload whose last
         * fields are gone - two launches could then collide on the part that fit. */
        if (need <= 0 || (size_t)need >= sizeof(rec)) {
            HB_LOGE("app", "%s refused: the authorisation record does not fit (%d bytes, room %u)",
                    id, need, (unsigned)sizeof(rec));
            return HB_ERR_PAYLOAD;
        }
        /* C01 says an offensive app cannot start without an authorisation record
         * written first. The write's result was discarded, so on a device with no
         * card, an unformatted card or a full one, the app started and the case
         * file had no record of the launch - the claim was true of the code path
         * and false of the product. A card failure is a refusal a person can act
         * on, so the launch stops here and says why (Q22 closed). */
        const hb_result_t wr = hb_evidence_write("authorisation.log", rec, strlen(rec), id, sha, sizeof(sha));
        /* HB_ERR_ALREADY_RECORDED is success here: the record for these exact bytes exists.
         * Every other result means the record does not exist and the launch stops. */
        if (wr != HB_OK && wr != HB_ERR_ALREADY_RECORDED) {
            HB_LOGE("app", "%s refused: authorisation record not written (%d)", id, (int)wr);
            return HB_ERR_STATE;
        }
        HB_LOGI("app", "%s authorised under %s", id, (sc && sc->cidr[0]) ? sc->cidr : "no scope");
    }
    s_refusal[0] = 0;
    if (s->app->start) {
        const hb_result_t r = s->app->start();
        if (r != HB_OK) {
            /* Q364 closed: the sentence the refusal page shows. A hook that named its resource through hb_app_refuse()
             * gets that sentence; one that only returned a code still gets a sentence naming the app and the
             * code, so the page is never blank and never draws the app that failed to start. */
            if (s_refusal[0] == 0) {
                snprintf(s_refusal, sizeof(s_refusal), "%s could not start (%d)", s->app->name, (int)r);
            }
            HB_LOGE("app", "%s start failed (%d): %s", id, (int)r, s_refusal);
            return r;
        }
    }
    s_refusal[0] = 0;
    s->armed = false;   // the run this confirmation was given for, and only that run, spends it
    s->state = HB_APP_RUNNING;
    HB_LOGI("app", "%s started", id);
    return HB_OK;
}

hb_result_t hb_app_stop(const char *id)
{
    slot_t *s = find_slot(id);
    if (!s) return HB_ERR_ARG;
    if (s->state == HB_APP_STOPPED) return HB_OK;
    if (s->app->stop) s->app->stop();
    s->state = HB_APP_STOPPED;
    /* An arm is a confirmation for one launch, and a launch consumes it. A stop ends whatever was confirmed, so a
     * second press cannot reuse it: the operator's confirmation belongs to the run they gave it for. */
    if (s->armed) { s->armed = false; HB_LOGW("app", "%s disarmed by its stop", id); }
    if (strcmp(s_fg, id) == 0) s_fg[0] = 0;
    HB_LOGI("app", "%s stopped", id);
    return HB_OK;
}

void hb_app_disarm_all(const char *why)
{
    for (size_t i = 0; i < sizeof s_slots / sizeof s_slots[0]; i++) {
        if (!s_slots[i].app || !s_slots[i].armed) continue;
        s_slots[i].armed = false;
        HB_LOGW("app", "%s disarmed: %s", s_slots[i].app->id, why);
    }
}

hb_app_state_t hb_app_state(const char *id)
{
    slot_t *s = find_slot(id);
    return s ? s->state : HB_APP_STOPPED;
}

const char *hb_app_foreground(void) { return s_fg; }

hb_result_t hb_app_refuse(const char *what)
{
    snprintf(s_refusal, sizeof(s_refusal), "%s", (what && what[0]) ? what : "a resource it needs");
    return HB_ERR_RESOURCE;
}

const char *hb_app_refusal(void) { return s_refusal; }

void hb_app_set_foreground(const char *id)
{
    if (!id) { s_fg[0] = 0; return; }
    snprintf(s_fg, sizeof(s_fg), "%s", id);
}

void hb_app_tick(uint32_t dt_ms)
{
    for (size_t i = 0; i < s_count; i++)
        if (s_slots[i].state == HB_APP_RUNNING && s_slots[i].app->tick)
            s_slots[i].app->tick(dt_ms);
}

uint32_t hb_app_crashes(void) { return s_crashes; }

void hb_app_note_crash(const char *id)
{
    slot_t *s = find_slot(id);
    s_crashes++;
    if (!s) { hb_event_publish_simple(HB_EV_APP_CRASHED, 0, 0); return; }
    s->crashes++;
    // Restart once. A second crash leaves it stopped and visible; an app that
    // was capturing is never restarted silently.
    if (s->crashes < 2) {
        /* A11: the restart is a launch like any other and it can be refused - a needs_confirm app whose arm was
         * spent, a gate that says no, a start hook that fails. The log said "restarting once" whatever happened,
         * so a device with an app that could not come back read as one that had, and the app sat STOPPED rather
         * than FAILED. The result is read now and the state follows it. */
        s->state = HB_APP_STOPPED;
        const hb_result_t r = hb_app_launch(id);
        if (r == HB_OK) {
            HB_LOGW("app", "%s crashed, restarted once", id);
        } else {
            s->state = HB_APP_FAILED;
            HB_LOGE("app", "%s crashed and the restart was refused (%s), left failed", id, hb_result_name(r));
        }
    } else {
        s->state = HB_APP_FAILED;
        HB_LOGE("app", "%s failed twice, left stopped", id);
    }
    hb_event_publish_simple(HB_EV_APP_CRASHED, 0, 0);
}

const char *hb_cat_name(hb_app_cat_t c)
{
    switch (c) {
    case HB_CAT_RADIO:   return "RADIO";
    case HB_CAT_TOOLS:   return "TOOLS";
    case HB_CAT_DEFENCE: return "DEFENCE";
    default:             return "SYSTEM";
    }
}
