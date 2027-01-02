#include "hb_apps.h"
#include "hb_ui.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include "hb_evidence.h"
#include "hb_gate.h"
#include "hb_effect.h"
#include "hb_trust.h"
#include "hb_sys.h"
#include "hb_config.h"
#include "hb_lock.h"
#include "hb_token.h"
#include "hb_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The scope-token caveat, in the list rather than beside it: on a 170 px board it
// is nine lines and left no room for the rows or the buttons.
#define MISSION_NOTE \
    "Every offensive app refuses to start without a signed scope token naming the " \
    "target, the operator and an expiry. The device verifies it; every action it " \
    "unlocks is written into the case."

static lv_obj_t *s_body;
/* Q: SAVE NOTE is a button whose whole purpose is to add a record to the case, and it
 * reported the outcome to the log and nowhere else - the screen redrew identically whether
 * the record was written, already there, or refused. The last outcome is a row now. */
static char s_last[80];
static bool s_have_last;
static bool s_last_ok;

static void evidence_cb(lv_event_t *e);

/* ---------------------------------------------------------------- first use, once per device
 *
 * C01. The device has never verified a token, so there is nothing on it to verify one against:
 * the token and the key it names arrive together, as two files, and the person who put them there
 * is the one who decides. That is why the screen shows the key's fingerprint and the key id the
 * token names, and asks. It shows no verdict, because nothing has been verified at this point: the
 * id was peeked out of the header and the fingerprint is a hash of the file beside it. The sentence
 * on the page says exactly that, and the confirming button is the operator's own act.
 */
static bool s_first_use;
static char s_fu_fp[HB_TRUST_FP_HEX + 1];
static char s_fu_pem[900];
static uint32_t s_fu_id;
static char s_fu_err[220];

static size_t fu_read(const char *path, char *buf, size_t cap)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(buf, 1, cap, f);
    fclose(f);
    return n;
}

static void first_use_clear(void)
{
    s_first_use = false;
    s_fu_fp[0] = 0;
    s_fu_pem[0] = 0;
    s_fu_id = 0;
    s_fu_err[0] = 0;
}

/* The page is rebuilt rather than patched: the bar and the body have to read the same decision,
 * and the bar is built once in view(). A render() from here would leave the four normal actions
 * under a question, which is how the operator could press NEW while being asked to trust a key. */
static void first_use_begin(void)
{
    static char blob[HB_TOKEN_MAX_LEN];
    char path[128];
    first_use_clear();
    snprintf(path, sizeof path, "%s/inbox/token.qrt", hb_hal_storage_root());
    size_t n = fu_read(path, blob, sizeof blob);
    if (!n) {
        snprintf(path, sizeof path, "%s/tokens/token.qrt", hb_hal_storage_root());
        n = fu_read(path, blob, sizeof blob);
    }
    if (!n) {
        snprintf(s_fu_err, sizeof s_fu_err,
                 "refused: no token was found. Put token.qrt beside trust.pem in inbox/ and tap "
                 "TOKEN again. Nothing was trusted.");
        hb_ui_open_app("mission");
        return;
    }
    if (hb_token_peek_key_id((const uint8_t *)blob, n, &s_fu_id) != HB_TOKEN_OK) {
        snprintf(s_fu_err, sizeof s_fu_err,
                 "refused: the token file is not a token this build reads, so the key it names "
                 "cannot be shown. Nothing was trusted.");
        hb_ui_open_app("mission");
        return;
    }
    snprintf(path, sizeof path, "%s/inbox/trust.pem", hb_hal_storage_root());
    const size_t pn = fu_read(path, s_fu_pem, sizeof s_fu_pem - 1);
    if (!pn) {
        /* Which of the two is wrong, by name, the way the no-card refusal names the card. */
        snprintf(s_fu_err, sizeof s_fu_err,
                 "refused: the token names key %lu, and there is no trust.pem beside it in inbox/. "
                 "Nothing was trusted.", (unsigned long)s_fu_id);
        s_fu_pem[0] = 0;
        hb_ui_open_app("mission");
        return;
    }
    s_fu_pem[pn] = 0;
    if (hb_trust_fingerprint_of(s_fu_pem, s_fu_fp) != HB_OK) {
        snprintf(s_fu_err, sizeof s_fu_err,
                 "refused: the key in trust.pem could not be read, so its fingerprint cannot be "
                 "shown for you to compare. Nothing was trusted.");
        s_fu_pem[0] = 0;
        hb_ui_open_app("mission");
        return;
    }
    s_first_use = true;
    hb_ui_open_app("mission");
}

static void trust_yes_cb(lv_event_t *e)
{
    (void)e;
    const hb_result_t r = hb_trust_offer(s_fu_id, s_fu_pem, true);
    if (r != HB_OK) {
        snprintf(s_fu_err, sizeof s_fu_err, "refused: %s", hb_trust_last_refusal());
        s_first_use = false;
        hb_ui_open_app("mission");
        return;
    }
    HB_LOGI("mission", "first use: trusted key %lu", (unsigned long)s_fu_id);
    first_use_clear();
    hb_ui_open_app("mission");
}

static void trust_no_cb(lv_event_t *e)
{
    (void)e;
    first_use_clear();
    hb_ui_open_app("mission");
}

/* The sentence is the panel's own header on this page, and the fingerprint and the token row sit
 * under it. They are placed here rather than through hb_app_body_h() because that body reserves one
 * line box for each label a panel leads with, and this label wraps: reserving 17 px for a 45 px
 * sentence drew the fingerprint over it. Positioning them in this view keeps the shared frame out of
 * a screen that is asking a question nobody else asks.
 *
 * What the numbers say on the 320x240 board: the panel can be about 95 px tall before the action bar
 * reaches the status strip. The sentence takes 45 of those, the fingerprint 30 and the token row 22,
 * plus 12 of panel padding - 109. So the token row is the one that does not fit, and it is the one
 * left out first: the fingerprint is what the operator compares, and the sentence says so. */
static int first_use_header(lv_obj_t *panel, int y, int w)
{
    const char *t = s_fu_err[0] ? s_fu_err : hb_trust_first_use_sentence();
    lv_obj_t *l = hb_label(panel, t, s_fu_err[0] ? HB_C_DANGER : HB_C_WARN, hb_fonts()->f_xs);
    lv_obj_set_width(l, (lv_coord_t)w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, (lv_coord_t)y);
    lv_obj_update_layout(l);
    return (int)lv_obj_get_height(l);
}

/* Q478: the sentence a refused install leaves on the panel. Empty when the last install worked. */
static char s_install_refused[128];
/* The press Q482 closed is about. Kept so a host probe can press the button the page drew instead of guessing at a
 * clickable object that carries the same word somewhere else in the tree. */
static lv_obj_t *s_token_btn;

/* Q482 closed: the name of the token the next press would install, once a press has resolved it and drawn it. Empty means
 * no press has asked yet. A press installs only the file it named, so the confirmation a person gives is a
 * confirmation of a name they can read rather than of whatever arrived last. */
static char s_install_pending[64];
/* The bytes the pending name referred to. A name alone is not the question: the file can be replaced between the
 * two presses, and then the person confirms one token and a different one is installed. */
static uint32_t s_install_pending_fp;

/* Which file the press would install: inbox/ first, then tokens/, the same two places the press has always looked,
 * named here once so the note and the install cannot disagree about it. */
/* The file's own fingerprint: its size and an FNV-1a over its bytes. The confirmation a person gives is a
 * confirmation of these bytes in this place, so a file replaced between the two presses is a different question
 * rather than the one they answered. */
static uint32_t token_fingerprint(FILE *f, long *size)
{
    uint32_t h = 2166136261u;
    long n = 0;
    int c;
    while ((c = fgetc(f)) != EOF) {
        h ^= (uint32_t)(unsigned char)c;
        h *= 16777619u;
        n++;
    }
    if (size) *size = n;
    return h;
}

static bool install_candidate(char *path, size_t pn, const char **name, uint32_t *fp)
{
    static char rel[32];
    snprintf(path, pn, "%s/inbox/token.qrt", hb_hal_storage_root());
    FILE *f = fopen(path, "rb");
    snprintf(rel, sizeof rel, "inbox/token.qrt");
    if (!f) {
        snprintf(path, pn, "%s/tokens/token.qrt", hb_hal_storage_root());
        f = fopen(path, "rb");
        snprintf(rel, sizeof rel, "tokens/token.qrt");
    }
    if (!f) return false;
    /* The name is the place the file was found, not a constant: a press that named inbox/token.qrt and a press
     * that found tokens/token.qrt were the same string, so the second answered the first. */
    long size = 0;
    const uint32_t h = token_fingerprint(f, &size);
    fclose(f);
    if (fp) *fp = h ^ (uint32_t)size;
    *name = rel;
    return true;
}
#ifdef HB_HOST_BUILD
lv_obj_t *hb_app_mission_token_button(void) { return s_token_btn; }
#endif

/* The mission screen is five pages, and the navigation is the title line: "STATE 1/5", "COUNTS 2/5", "RECORD 3/5",
 * "OWNER 4/5", "CAVEAT 5/5". The title line already existed and already said what the page was; the count is the one
 * thing it was missing, and it costs no pixel the body needs. A navigation row was the other option and it was
 * measured against the frame, not against the layout constants: on the t-embed the body is about 100 px (the bar
 * starts at y272), so a navigation row would have been paid for with a value row on every page - a control the
 * person can already reach with a key, bought with the record they opened the screen for.
 *
 * The pages are ordered the way a person reads them: what the device is (STATE), what the authority is bounded by
 * (COUNTS), what has been recorded (RECORD), who is acting (OWNER), and the one paragraph that qualifies all of it
 * (CAVEAT). Short BOOT activates, and on four of these five pages there is nothing to activate, which is correct:
 * D141 records it so that nobody later "fixes" it by giving a read-only page an action. A short press of the other
 * button moves to the next page, on every board, because a page you cannot see you are on is a page you cannot
 * leave. */
typedef enum { MP_STATE = 0, MP_COUNTS, MP_RECORD, MP_OWNER, MP_CAVEAT, MP_N } mp_page_t;
static mp_page_t s_page;
static lv_obj_t *s_title;                       /* the panel's title label, rewritten when the page moves */
static const char *const k_page_name[MP_N] = { "STATE", "COUNTS", "RECORD", "OWNER", "CAVEAT" };

static void page_title(char *buf, size_t n)
{
    /* The last page says it is the last page: a refusal a person cannot see is a page that looks stuck. */
    snprintf(buf, n, "%s %d/%d%s", k_page_name[s_page], (int)s_page + 1, (int)MP_N,
             s_page == MP_N - 1 ? " - last" : "");
}

static void render(void);

/* Q613 closed: the turn is asked for by the reader, where the focus decision is made, and not by a key handler on the panel.
 * NEXT is the one key LVGL's keypad path takes for focus movement and never forwards to a widget, so the handler that
 * used to sit here could not fire on any board however the group was set - it was dead code that looked like a
 * mechanism. The rule is one rule at three levels: the body scrolls while it can, the ring steps while there is an
 * object after it, and the page turns when there is not.
 *
 * No wrap. The last page refuses, and the title says so, because on a device with a 5/5 indicator a wrap hides where
 * the person is. The refusal returns false rather than pretending, so the key falls through to the focus as before. */
static bool mission_page_turn(int dir)
{
    if (dir > 0) {
        if (s_page >= MP_N - 1) return false;
        s_page = (mp_page_t)((int)s_page + 1);
    } else {
        if (s_page <= MP_STATE) return false;
        s_page = (mp_page_t)((int)s_page - 1);
    }
    char t[32];
    page_title(t, sizeof t);
    if (s_title) lv_label_set_text(s_title, t);
    render();
    return true;
}

/* Q780: the trust state the page is about to draw, resolved once. The harness override lives here rather than in the
 * page body so the frame's expectation and the page read the same lines - an expectation that resolved the state
 * differently from the page would assert one state's row against another state's frame, which is the defect the
 * sweep was reporting as a missing row. */
/* Q789: the words these pages draw live here, once. The harness's expectation reads them from this file instead of
 * carrying its own copy - a copy drifts from the page silently, and the copy wins the argument because it is the copy
 * that runs. The draw sites below use these same constants, so there is nothing to drift from. */
static const char *const ROW_COUNTS[] = { "Bound", "Expiry", "Out of scope", "Gate refusals", NULL };
static const char *const ROW_RECORD[] = { "Case", "Artifacts", "Name", NULL };
/* Q13: how the records are vouched for, in one sentence, drawn in the band above the RECORD page's body. It is the
 * page's verdict, and a verdict that sits in the scrolling content is a verdict a person can be looking past - the
 * reason app-deauth's band exists. The words are the ones the records themselves carry. */
static const char UNSEALED_SENTENCE[] =
    "NOT SEALED: this device has no provisioning key, so every record is written unsealed and says so in its own bytes";
/* The same caveat for a panel that cannot hold the full sentence and a row of the record. A caveat that does not fit
 * is shortened, never dropped: a page that says nothing about being unsealed is the defect this band answers, and it
 * does not become a smaller defect on a smaller screen. */
static const char UNSEALED_SHORT[] = "NOT SEALED: no key yet";
static const char *const ROW_OWNER[]  = { "Target", "Token", "Operator", NULL };
static const char *const TRUST_UNPROVISIONED = "No key has been trusted on this device.";
static const char *const TRUST_TRUSTED_PREFIX = "Trusted key";
static char s_trust_line[192];
static hb_trust_state_t mission_trust_state(void)
{
    hb_trust_state_t ts = hb_trust_state();
#ifdef HB_HOST_BUILD
    /* Fixture, labelled as one: the harness cannot lose a card or corrupt a store, so the three
     * refusing states are named here to be drawn. */
    const char *fs = getenv("HB_TRUST_STATE");
    if (fs != NULL) {
        if (strcmp(fs, "lost") == 0) ts = HB_TRUST_LOST;
        else if (strcmp(fs, "corrupt") == 0) ts = HB_TRUST_CORRUPT;
        else if (strcmp(fs, "no_card") == 0) ts = HB_TRUST_NO_CARD;
    }
#endif
    return ts;
}

static void render(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    const hb_scope_t *sc = hb_scope_current();
    char b[64];
    /* A row that does not fit its panel stacks its value under its name and becomes two or three lines
     * high, so on 170 px the record spent its whole height on three rows. The names shorten there, and the
     * verdict stays: Bound, Expiry, Out of scope, Case, Artifacts. */
    const bool narrow = lv_display_get_horizontal_resolution(lv_display_get_default()) < 240;

    /* ---- STATE: what this device is, and whether anything is wrong with it. ---------------------------- */
    if (s_page == MP_STATE) {
        /* A case the device will not file into outranks the trust state and sits above it: both rules want their
         * sentence first, and the one that says the record is not being written is the worse news. This row was
         * below the trust sentences for one render and check_rostate refused it on four of five boards - the row at
         * y220 on a body that ends above it - which is the guard doing its job. */
        if (!hb_evidence_case()[0])
            hb_app_note(s_body, "No case has been opened, so what is recorded here is not yet filed under one.",
                        HB_C_WARN);
        else if (hb_evidence_case_readonly(NULL, 0))
            hb_app_row(s_body, "Case state", "read-only", HB_C_WARN);
        /* The state of the device comes first on the page, above every number in the set: a person opening this
         * screen is asking one question - is my device set up, and is anything wrong with it - and the numbers on
         * the next page are the evidence for the answer, not the answer itself.
         *
         * One state, one sentence, chosen by the same positive enumeration the condition uses (rule 11). */
        hb_trust_state_t ts = mission_trust_state();
        s_trust_line[0] = 0;
        if (ts == HB_TRUST_LOST || ts == HB_TRUST_CORRUPT || ts == HB_TRUST_NO_CARD) {
            const char *why = hb_trust_refusal(ts);
            if (why != NULL) {
                /* A row would ellipsise the sentence at the card's width, and this is the one
                 * sentence on the page that must be readable whole: it says what is wrong and where
                 * the fix lives. The note wraps instead. */
                char line[192], nm[32];
                snprintf(nm, sizeof nm, "%s", hb_trust_state_name(ts));
                if (nm[0] >= 'a' && nm[0] <= 'z') nm[0] = (char)(nm[0] - 32);
                snprintf(line, sizeof line, "%s: %s", nm, why);
                hb_app_note(s_body, line, HB_C_DANGER);
                snprintf(s_trust_line, sizeof s_trust_line, "%s", line);
            }
        } else if (ts == HB_TRUST_UNPROVISIONED) {
            /* The first of the three states, and the one a device is in when it is handed to somebody: the badge
             * says UNPROVEN and this says what that means. Two notes and not a row, for the same reason the
             * refusal is a note - a row ellipsises, and this is the sentence the page exists to say. */
            hb_app_note(s_body, "NOT SET UP YET", HB_C_WARN);
            hb_app_note(s_body, TRUST_UNPROVISIONED, HB_C_TXT2);
            snprintf(s_trust_line, sizeof s_trust_line, "%s", "No key has been trusted on this device.");
        }
        if (ts == HB_TRUST_TRUSTED) {
            /* 11n/11o: the key the device trusts had no reader on any surface. The operator's question is
             * "which key am I trusting", and the answer is the id the evidence records carry plus a
             * fingerprint they can hold against the card. 64 hex is wider than any card, so the note gives
             * the start and says it is the start - enough to compare, not enough to fake. A note rather than
             * a row: a row ellipsises, and a fingerprint cut off mid-hex is worse than none. */
            char line[112];
            snprintf(line, sizeof line, "%s %lu, fingerprint starts %.8s", TRUST_TRUSTED_PREFIX,
                     (unsigned long)hb_trust_key_id(), hb_trust_fingerprint());
            hb_app_note(s_body, line, HB_C_TXT2);
            snprintf(s_trust_line, sizeof s_trust_line, "%s", line);
        }
    }

    /* ---- COUNTS: what the authority is bounded by, and what it has refused. ---------------------------- */
    if (s_page == MP_COUNTS) {
        hb_app_row(s_body, ROW_COUNTS[0], hb_scope_mode_str(), HB_C_TXT2);
        {
            char ex[48];
            hb_scope_expiry_value(ex, sizeof ex);
            if (narrow && !hb_scope_active()) snprintf(ex, sizeof ex, "none");
            hb_app_row(s_body, ROW_COUNTS[1], ex, HB_C_TXT2);
        }
        snprintf(b, sizeof(b), "%lu", (unsigned long)hb_scope_denied());
        hb_app_row(s_body, ROW_COUNTS[2], b,
                   hb_scope_denied() ? HB_C_WARN : HB_C_TXT2);
        /* Q267 closed: the count the recon page's note promised, on the page that installs the scope - the one that
         * renders. hb_gate_refusals() had no reader on any surface: the sentence said "the refusal is counted"
         * and nothing showed the number. */
        snprintf(b, sizeof(b), "%lu", (unsigned long)hb_gate_refusals());
        hb_app_row(s_body, ROW_COUNTS[3], b, hb_gate_refusals() ? HB_C_WARN : HB_C_TXT2);
    }

    /* ---- RECORD: what has been written down, and under which case. ------------------------------------- */
    if (s_page == MP_RECORD) {
        hb_app_row(s_body, ROW_RECORD[0], hb_evidence_case(), HB_C_TXT2);
        /* The read-only row is not here: an unhealthy case puts its state on the first page, above this one. */
        snprintf(b, sizeof(b), "%u", (unsigned)hb_evidence_count());
        hb_app_row(s_body, ROW_RECORD[1], b, HB_C_TXT2);
        hb_app_row(s_body, ROW_RECORD[2], hb_scope_active() ? sc->name : "-", HB_C_TXT2);
        /* Q652 part 3: every record this device writes says in its own bytes how it is vouched for, and the page says
         * the same thing in words rather than leaving the reader to open a record. The sentence is drawn only when it
         * is true: a provisioned board says nothing here, because there is nothing missing. Q13: it is in the band
         * above this body, not in it - this body holds three rows on the wide panels and two on the narrow ones, and a
         * note appended after them was the part that scrolled away (measured: the note was created and never drawn). */
    }

    /* ---- OWNER: who is acting, and on what. ----------------------------------------------------------- */
    if (s_page == MP_OWNER) {
        /* "Assessment" and its value do not fit one line on a 170 px card, so the row stacks and costs 32 px of a
         * 100 px body - which is the whole page's overflow. The name shortens there, the way Bound, Expiry and the
         * rest already shorten on the same card, and the verdict (the scope id) stays. */
        hb_app_row(s_body, narrow ? "Scope" : "Assessment", hb_scope_active() ? sc->id : "none",
                   hb_scope_active() ? HB_C_TXT : HB_C_DISABLED);
        hb_app_row(s_body, ROW_OWNER[0], hb_scope_active() ? sc->cidr : "-", HB_C_TXT2);
        // The token id is the row, not a yes/no: "confirmed" is a state a reader has
        // to take on trust, and the id is the thing the evidence records carry.
        hb_app_row(s_body, ROW_OWNER[1], sc->token_installed ? sc->token_id : "none",
                   hb_scope_confirmed() ? HB_C_OK : HB_C_WARN);
        hb_app_row(s_body, ROW_OWNER[2], sc->token_installed ? sc->operator_name : "-", HB_C_TXT2);
        /* Q213 closed: this row was labelled "Expiry" and drew the mode string, so the answer to "when does my
         * authority end" was "session cap". Two rows now, because they are two facts: the bound is what
         * kind of limit it is (and whether the instant can be trusted), the expiry is the instant. */
        if (s_have_last) hb_app_row(s_body, "Last save", s_last, s_last_ok ? HB_C_OK : HB_C_WARN);
        /* Q590: a device provisioned on first use says so, until an owner exists - which is the moment a PIN is set.
         * The sentence is the register's, rendered here rather than invented here, and the date and the key are read
         * from what hb_trust_offer wrote when it accepted, not from a second copy. It matters because trust on first
         * use means the first person to hold an unprovisioned device owns it, and nothing at the press can change
         * that - so the honest thing is to tell the person what they are looking at. It sits on this page because it
         * is a fact about who owns the device, which is this page's question. */
        if (hb_trust_state() == HB_TRUST_TRUSTED && !hb_lock_is_set()) {
            const char *fp = hb_trust_fingerprint();
            char shortfp[10] = "";
            if (fp && strlen(fp) >= 8) snprintf(shortfp, sizeof shortfp, "%.4s-%.4s", fp, fp + 4);
            const int32_t when = hb_config_get_i32("trust.when", 0);
            char line2[160];
            if (when > 0) {
                /* The day comes from the clock's own module, the way every other time on the glass does: a caller
                 * that formats its own date has decided for itself what a defensible moment is. */
                snprintf(line2, sizeof line2, "NO OWNER YET: provisioned on first use, %s, key %s.",
                         hb_sys_date_of_str(when), shortfp);
            } else {
                snprintf(line2, sizeof line2, "NO OWNER YET: provisioned on first use, key %s.", shortfp);
            }
            hb_app_note(s_body, line2, HB_C_WARN);
            hb_app_note(s_body, "This key was trusted because it came on the card you inserted. "
                                "If that card is not yours, wipe this device and set it up again.", HB_C_TXT2);
        }
    }

    /* ---- CAVEAT: the one paragraph that qualifies everything above it. --------------------------------- */
    if (s_page == MP_CAVEAT) {
        hb_app_note(s_body, MISSION_NOTE, HB_C_TXT2);
    }

    /* The answer to a press, on whatever page the press happened on. The action bar is on every page, so TOKEN can be
     * pressed from any of them, and the notes lived on the owner page only for one build - which meant a press from
     * STATE, COUNTS, RECORD or CAVEAT drew nothing at all, the dead end Q478 names coming back one page over. */
    /* Q478: a refused install used to answer with a log line and a redraw, so the person tapping
     * Install saw the identical screen whether the token was refused or nothing happened. A
     * failure with no sentence and no action is a dead end; this one says what happened and what
     * to do next, and it clears when an install succeeds. */
    if (s_install_refused[0]) hb_app_note(s_body, s_install_refused, HB_C_WARN);
    /* Q482 closed: the file the next press installs, named on the glass before the press that installs it. */
    if (s_install_pending[0]) {
        char ask[128];
        snprintf(ask, sizeof ask, "Install %s? Press TOKEN again to confirm.", s_install_pending);
        hb_app_note(s_body, ask, HB_C_WARN);
    }
}

static void new_scope_cb(lv_event_t *e)
{
    (void)e;
    hb_scope_begin("mission-screen", "lab-assessment", "192.168.1.0/24", 120);
    s_install_pending[0] = 0;
    render();
}

static void install_cb(lv_event_t *e)
{
    (void)e;
    /* On a device that has never verified a token there is no key for one to verify against, so
     * this is not an install: the token and the key beside it are read and shown, and the person
     * confirms. Once a key is trusted this path is the ordinary install again. */
    if (hb_trust_state() == HB_TRUST_UNPROVISIONED) { first_use_begin(); return; }
    // A token arrives by the file transfer page, which lands it in inbox/. The
    // tokens/ directory is the same thing for an operator who copied it onto the
    // card by hand, so both are tried and the second only if the first is absent.
    char path[96];
    const char *name = NULL;
    uint32_t fp = 0;
    if (!install_candidate(path, sizeof path, &name, &fp)) {
        s_install_pending[0] = 0;
        snprintf(s_install_refused, sizeof s_install_refused,
                 "No token on the card: put one in inbox/ or tokens/, then press TOKEN.");
        render();
        return;
    }
    /* The first press names the file; the second installs the file it named. A different file is a different
     * question, so it replaces the name instead of answering the first one - a confirmation cannot be carried
     * from one token to the next by timing. */
    if (strcmp(s_install_pending, name) != 0 || s_install_pending_fp != fp) {
        snprintf(s_install_pending, sizeof s_install_pending, "%s", name);
        s_install_pending_fp = fp;
        s_install_refused[0] = 0;
        render();
        return;
    }
    s_install_pending[0] = 0;
    s_install_pending_fp = 0;
    /* Q591 closed: on a device that has an owner the card press asks for something. Presence is the owner standing at the
     * device - the PIN was entered and the window has not lapsed - and the management token is the route for an
     * operator who is not at the device, which is the transfer page's. The press is refused with what is missing
     * rather than with "failed", because a refusal nobody can read is one people work around. On a fresh device
     * there is no owner to ask, and that press stays open above. */
    if (hb_gate_check(HB_EFFECT_CARD_WRITE, HB_AUTH_PRESENCE) != HB_GATE_ALLOW) {
        snprintf(s_install_refused, sizeof s_install_refused,
                 "Token not installed: this device has an owner and nobody proved they were at it. "
                 "Enter the PIN, or use the transfer page.");
        render();
        return;
    }
    hb_result_t r = hb_scope_install_token_file(path);
    if (r != HB_OK) {
        HB_LOGW("mission", "token refused: %s", hb_scope_last_refusal());
        snprintf(s_install_refused, sizeof s_install_refused,
                 "Token refused: %s. Copy a fresh token to the card, then press Install again.",
                 hb_scope_last_refusal());
    } else {
        s_install_refused[0] = 0;
    }
    render();
}

static bool s_confirm_end;

static void end_yes_cb(lv_event_t *e)
{
    (void)e;
    s_confirm_end = false;
    hb_scope_end();
    /* The confirmation a gated app was given was given for that scope. Closed, it is a confirmation for nothing, and an
     * app armed before the scope ended must not launch into the next one on it. */
    hb_app_disarm_all("the scope it was armed for ended");
    render();
}

static void end_no_cb(lv_event_t *e)
{
    (void)e;
    s_confirm_end = false;
    render();
}

/* END is the one irreversible action on this page: it closes the case. A symbol bar makes a wrong tap
 * cheap to make and impossible to undo, and no legend prevents a wrong tap - so END asks first, in the
 * bar, without costing a record row. */
static void end_cb(lv_event_t *e)
{
    (void)e;
    s_confirm_end = true;
    render();
}

/* Q483 closed: this button used to write the sentence "operator note: passive survey, no active testing performed" into
 * the chain, and the device cannot know that. A person who transmitted could press it afterwards and the trail
 * would carry, with the standing of a record this device wrote, a statement that they did not. So the record now
 * carries what the device does know - which case, how many records the chain holds, how many refusals the gate has
 * answered, and which scope and operator the token names - and says plainly that it makes no claim about conduct.
 * A statement about what the operator did is theirs to make; the device's part is to record what it saw. */
typedef struct {
    const char *case_id;
    unsigned records;
    unsigned refusals;
    unsigned effects;
    const char *scope_id;
    const char *operator_name;
    const char *token_id;
} hb_mission_observed_t;

static size_t note_build(char *out, size_t cap, const hb_mission_observed_t *o)
{
    if (!out || cap == 0 || !o) return 0;
    const int n = snprintf(out, cap,
                           "observed by this device when this record was written\n"
                           "case: %s\n"
                           "records in the chain: %u\n"
                           "gate refusals so far: %u\n"
                           "effects recorded: %u\n"
                           "scope: %s\n"
                           "operator: %s\n"
                           "token: %s\n"
                           "conduct: not stated - this record carries what the device observed; a claim about what "
                           "the operator did is the operator's to make\n",
                           o->case_id && o->case_id[0] ? o->case_id : "none", o->records, o->refusals,
                           o->effects,
                           o->scope_id && o->scope_id[0] ? o->scope_id : "none",
                           o->operator_name && o->operator_name[0] ? o->operator_name : "none",
                           o->token_id && o->token_id[0] ? o->token_id : "none");
    if (n < 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

static lv_obj_t *s_evidence_btn;

/* The probe reads the button the page drew, rather than sending a click at a widget it found by name. */
lv_obj_t *hb_app_mission_evidence_button(void) { return s_evidence_btn; }

static void evidence_cb(lv_event_t *e)
{
    (void)e;
    const hb_scope_t *sc = hb_scope_current();
    char note[512];
    char sha[65];
    hb_mission_observed_t o = {
        .case_id = hb_evidence_case(),
        .records = (unsigned)hb_evidence_count(),
        .refusals = (unsigned)hb_gate_refusals(),
        .effects = (unsigned)hb_effect_recorded_count(),
        .scope_id = sc ? sc->id : "",
        .operator_name = sc ? sc->operator_name : "",
        .token_id = sc ? sc->token_id : "",
    };
    size_t n = note_build(note, sizeof note, &o);
    if (n == 0) {
        /* A record that does not fit is dropped rather than truncated: half a record reads as a whole one. */
        s_last_ok = false;
        snprintf(s_last, sizeof s_last, "%s", "not recorded: the note did not fit");
        s_have_last = true;
        render();
        return;
    }
    /* One record per press, and each names its own moment: the body changes when the observation does, so the
     * store's "already recorded" answer now means what it says. */
    /* The 18 Dec audit, item 23: this was "observed-%04u.txt" with the record count plus one in the hole - a number
     * rebuilt from another component's counter, in a name the writer does not use as a number at all: it is a stem,
     * and the real name is derived from the digest. A stem that claims to be a count is a number that can disagree
     * with the thing it describes and nobody would see it. The stem names the kind of record and nothing else. */
    char fname[32];
    snprintf(fname, sizeof fname, "observed.txt");
    const hb_result_t r = hb_evidence_write(fname, note, n, "mission", sha, sizeof(sha));
    HB_LOGI("mission", "evidence write: %s", hb_result_name(r));
    s_last_ok = (r == HB_OK || r == HB_ERR_ALREADY_RECORDED);
    snprintf(s_last, sizeof s_last, "%s", r == HB_ERR_ALREADY_RECORDED
             ? "already in the case" : hb_result_name(r));
    s_have_last = true;
    render();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93). The note lives in the body, not beside it:
    // this paragraph is nine lines on a 170 px board and there is no room for it,
    // the rows and the bar at once. Inside the scroll it stays readable and the
    // buttons stay on the screen.
    /* The state is decided before the bar exists, because the bar draws the actions for it: a bar
     * built first shows NEW while the page is asking to trust a key, and the operator can press it. */
    if (getenv("HB_FIRST_USE")) {
        /* Fixture: the state a person meets once per device has to be a frame somebody looked at,
         * and the harness is the only place that can produce it. */
        first_use_clear();
        s_first_use = true;
        snprintf(s_fu_fp, sizeof s_fu_fp, "%s",
                 "9f2c41ab7d0e5583c6b19f4a2d77e0c38b5a61df04e9c27a3d5b80f6c1e4a972");
        s_fu_id = 7;
    }
    if (getenv("HB_FIRST_USE_ERR")) {
        first_use_clear();
        s_first_use = true;
        snprintf(s_fu_err, sizeof s_fu_err,
                 "refused: the token names key 7, and there is no trust.pem beside it in inbox/. "
                 "Nothing was trusted.");
    }
    lv_obj_t *bar = hb_app_bar(parent);
    /* Below 240 px the four actions are symbols, because four word labels need 171 px and the bar has
     * 126 there: + starts a scope, the keyboard installs a token, the stop square ends it, the floppy
     * saves the note. All four glyphs are in the bar's face - hb_font_has() is 1 for each of them at
     * runtime - and EDIT (U+F044) is the one LVGL symbol this face does not carry, so it is not used. */
    const bool narrow = lv_display_get_horizontal_resolution(lv_display_get_default()) < 240;
    /* HB_CONFIRM_END renders the confirmation without a tap, the way HB_FORCE_REFUSAL renders the refusal
     * pages: the state a destructive action puts the page in has to be a frame somebody looked at. */
    if (getenv("HB_CONFIRM_END")) s_confirm_end = true;
    if (s_first_use) {
        /* Item 10: this cell goes back, and it is not called Back. The page already carries one back control, in
         * the header on a panel that has one and in the status row on the one that does not; a second control
         * wearing the same word in a different place is the placement ambiguity this row exists to end. The cell
         * says what it does to the card - the key was not trusted, not now. */
        if (s_fu_err[0]) hb_button_sm(bar, "NOT NOW", HB_C_TXT2, trust_no_cb, NULL);
        else {
            hb_button_sm(bar, "TRUST THIS KEY", HB_C_WARN, trust_yes_cb, NULL);
            hb_button_sm(bar, "CANCEL", HB_C_TXT2, trust_no_cb, NULL);
        }
    } else if (s_confirm_end) {
        hb_button_sm(bar, "CONFIRM END", HB_C_WARN, end_yes_cb, NULL);
        hb_button_sm(bar, "CANCEL", HB_C_TXT2, end_no_cb, NULL);
    } else {
        hb_button_sm(bar, narrow ? LV_SYMBOL_PLUS : "NEW", HB_C_BLUE, new_scope_cb, NULL);
        s_token_btn = hb_button_sm(bar, narrow ? LV_SYMBOL_KEYBOARD : "TOKEN", HB_C_WARN, install_cb, NULL);
        hb_button_sm(bar, narrow ? LV_SYMBOL_STOP : "END", HB_C_TXT2, end_cb, NULL);
        s_evidence_btn = hb_button_sm(bar, narrow ? LV_SYMBOL_SAVE : "NOTE", HB_C_CYAN, evidence_cb, NULL);
    }
    lv_obj_update_layout(bar);
    hb_app_bar_check(bar);
    /* Compact when the panel cannot give the record three rows with the header and the gap in place: the
     * header and the gap go, the record stays. */
    int compact = hb_app_body_compact();
    /* The screen opens on the first page every time. A remembered page is a screen a person can be lost on, and
     * the state of the device is the reason they opened it. The harness names a page so each one can be framed;
     * the frame proves the page's content fits, not that a press reaches it. */
    s_page = MP_STATE;
#ifdef HB_HOST_BUILD
    {
        const char *pg = getenv("HB_MISSION_PAGE");
        if (pg != NULL) {
            const int v = (int)strtol(pg, NULL, 10);
            if (v >= 0 && v < (int)MP_N) s_page = (mp_page_t)v;
        }
    }
#endif
    /* Q13: the band is reserved before the body is sized, so the sentence has its own height and the body still
     * rounds to whole rows in what is left. Only the RECORD page carries it: that page's subject is the records and
     * how they are vouched for, and a provisioned device has nothing to say. It is decided here, after the page is
     * known and before the panel is built, because the page is what decides it. */
    bool band = (s_page == MP_RECORD) && !hb_evidence_sealing();
    const char *caveat = UNSEALED_SENTENCE;
    if (band) hb_app_band_reserve(hb_app_band_h_for(caveat));
    int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    /* A caveat that does not fit is shortened, never dropped. On the 240x135 board the full sentence leaves the body
     * no row at all, so that board carries the short one and the body keeps whatever is left, one row at the least.
     * A board that could not carry even the short one would not get the page, and that is a different conversation. */
    if (band && hb_app_rows_max() < 1) {
        caveat = UNSEALED_SHORT;
        hb_app_band_reserve(hb_app_band_h_for(caveat));
        body_h = hb_app_body_for((int)lv_obj_get_height(bar));
        if (hb_app_rows_max() < 1) {
            hb_app_band_reserve(0);
            body_h = hb_app_body_for((int)lv_obj_get_height(bar));
            band = false;
        }
    }
    char ttl[24];
    page_title(ttl, sizeof ttl);
    /* A compact panel drops the page's own title line, so on that board the counter moves into the top bar, where the
     * app's name sits: "Mission 2/5" says the same thing the title line says on the boards that have one. The shell
     * field is opt-in, so no other app's title changes. */
    if (compact && !s_first_use) {
        char top[32];
        snprintf(top, sizeof top, "Mission %d/%d", (int)s_page + 1, (int)MP_N);
        hb_ui_set_app_title(top);
    } else {
        hb_ui_set_app_title(NULL);
    }
    lv_obj_t *p = hb_app_panel(parent, (compact || s_first_use) ? NULL : ttl, body_h);
    /* Q13: above the body, below the title, in the panel's own flow - so it is drawn first and cannot scroll. The
     * band draws at the height its own wrapping takes, and the body is sized again from the height it really drew:
     * the font measurement can be one line short of the panel's narrower content width, and a body sized from the
     * plan instead of the drawing is a body whose first row the sentence sits on top of (measured on t-deck). */
    if (band) {
        lv_obj_t *bl = hb_app_band(p, caveat, HB_C_WARN);
        lv_obj_update_layout(p);
        const int real = bl ? (int)lv_obj_get_height(bl) + 4 : 0;
        if (real > 0) hb_app_band_reserve(real);
        body_h = hb_app_body_for((int)lv_obj_get_height(bar));
        if (body_h < hb_app_row_h()) body_h = hb_app_row_h();
    }
    /* The title line is the navigation: it says which page this is and how many there are, and it is the thing the
     * key handler rewrites when a press moves. A page you cannot see you are on is a page you cannot leave. */
    s_title = NULL;
    if (!compact && !s_first_use && lv_obj_get_child_cnt(p) > 0) {
        lv_obj_t *c0 = lv_obj_get_child(p, 0);
        if (lv_obj_check_type(c0, &lv_label_class)) s_title = c0;
    }
    lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE);
    hb_app_set_page_turn(mission_page_turn);
    {
        /* Q613 closed: this asked lv_group_get_default(), and nothing in the tree ever sets that default - the group the
         * indevs are attached to is hb_ui_group() (hb_ui.c:1503, hb_display_attach_group). So the panel was in a group
         * no press could reach, on every board: the page keys were wired to a handler nothing delivered to, and the
         * only reachable object on the page was the header's back control (measured: the reach count equalled the back
         * control's count on all four boards, and 0 on the cardputer, whose header has no back control). */
        lv_group_t *grp = hb_ui_group();
        if (grp) lv_group_add_obj(grp, p);
    }
    if (s_first_use) {
        /* No body: this page's three lines are placed here, in the order they are read. */
        s_body = NULL;
        /* The width has to be resolved before a wrapped label is given one: at creation the panel is
         * still 0 px wide, and a label given 0 wraps at every character - 1980 px of sentence, which
         * is what the first render of this page actually drew. */
        lv_obj_update_layout(p);
        const int32_t pad = (int32_t)lv_obj_get_style_pad_top(p, 0);
        const int32_t w = lv_obj_get_content_width(p);
        int y = (int)pad;
        y += first_use_header(p, y, w);
        if (!s_fu_err[0]) {
            char k[HB_TRUST_FP_HEX + 48];
            snprintf(k, sizeof k, "Key %lu  %s", (unsigned long)s_fu_id, s_fu_fp);
            lv_obj_t *l = hb_label(p, k, HB_C_TXT, hb_fonts()->f_xs);
            lv_obj_set_width(l, w);
            lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
            lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, (lv_coord_t)y);
            lv_obj_update_layout(l);
            y += (int)lv_obj_get_height(l);
            /* No Token row: the key id is on the fingerprint line, and with one token in the inbox
             * the file name is not what the operator compares. It cost 22 px the page did not have. */
        }
        lv_obj_set_height(p, (lv_coord_t)(y + pad));
        lv_obj_move_to_index(p, 0);
        return p;
    }
    lv_obj_t *body = hb_app_body_h(p, body_h);
    /* No row gap: the body is sized in whole rows of 22, and a 2 px gap made three rows need 70 px in a
     * 66 px body, so the fit cut the row the arithmetic had just granted. */
    lv_obj_set_style_pad_row(body, 0, 0);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    render();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "mission", .name = "Missions", .summary = "Assessment scope, confirmation, evidence",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_STORAGE_W, .icon = "mission",
    // Creating a scope is the act that unlocks everything else, so this screen
    // carries the token install step and cannot require a token or a confirmation
    // of its own, or no token could ever be installed. It used to ask to be armed,
    // which was a second lock on the one door with the key behind it.
    .needs_confirm = false,
    .view = view,
};

#ifdef HB_HOST_BUILD
/* The harness asserts the caveat page carries the note. The note is this file's string, so the expectation is read
 * from here rather than copied into the frame table, where it would be a second structure holding one fact. */
const char *hb_app_mission_note(void) { return MISSION_NOTE; }

/* Q780: the sentence the state block drew, and the state it drew it for. The frame's expectation is read from here
 * rather than copied into the harness, so the page and its check cannot drift into asserting different states. */
const char *hb_app_mission_trust_line(void) { return s_trust_line[0] ? s_trust_line : NULL; }
/* Q789: the rows and the two trust words, read from this file rather than copied into the harness. */
const char *const *hb_app_mission_row_words(int page)
{
    return page == 1 ? ROW_COUNTS : page == 2 ? ROW_RECORD : ROW_OWNER;
}
const char *hb_app_mission_unprovisioned_words(void) { return TRUST_UNPROVISIONED; }
const char *hb_app_mission_trusted_prefix(void) { return TRUST_TRUSTED_PREFIX; }
hb_trust_state_t hb_app_mission_trust_state(void) { return mission_trust_state(); }
#endif

hb_result_t hb_app_mission_register(void) { return hb_app_register(&APP); }
