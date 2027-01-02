#include "hb_hal.h"
#include "hb_console.h"
#include <esp_timer.h>
#include "hb_console_readonly.h"
#include "hb_sys.h"
#include "hb_claims.h"
#include "hb_lock.h"
#include "hb_card.h"
#include "hb_perm.h"
#include "hb_scope.h"
#include "hb_trust.h"
#include "hb_time.h"
#include "hb_versions.h"
#include "hb_evidence.h"
#include "hb_ckpt.h"
#include "hb_boottrust.h"
#include "hb_netmgr.h"
#include "hb_web.h"
#include "hb_config.h"
#include "hb_gate.h"
#include "hb_effect.h"
#include "hb_baseline.h"
#include "hb_detect.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifndef HB_HOST_BUILD
#include "driver/uart_vfs.h"
#include "driver/uart.h"
#include "esp_system.h"
#endif

/* The serial console, in two surfaces.
 *
 * Reads are open: help, info, claims, time, case, verify, head, manifest and the
 * lock query only report. There is nothing to authorise about a page of text, and
 * putting a token in front of it would mean an operator could not ask a device
 * what it is.
 *
 * Writes go through the gate as their own effect class, HB_EFFECT_CONSOLE_WRITE,
 * and are recorded like any other effect: the lock, the network it joins, the
 * management access point, the transfer page and a restart. A console write that
 * did not go through hb_effect_run would be a defect in the same table as the
 * others (docs/AUDIT/effects.md).
 *
 * Recovery is a third thing and it is not the normal command set. It exists only
 * on a device whose own manifest disowns the image it booted, it runs four
 * commands that can only make the device bootable again, and it says so on the
 * console and in every record it writes. A device that can reach the normal
 * console is not in recovery. */

static bool s_recovery;
/* Q333: the console's writes are behind the PIN, when a PIN is set. The console runs before the UI
 * does (qareen.c starts it before hb_ui_init()), so a device left on a bench with a serial lead
 * attached could change the network or restart itself without anyone proving they were the owner.
 * This is the session flag: `unlock <pin>` raises it, a wrong PIN does not, and it never survives a
 * restart because nothing here is persisted. hb_lock_verify() is the check, so the lockout - tries,
 * rounds and the wait - applies to the console exactly as it does to the keypad. */
static bool s_unlocked;
/* Q587 closed: the session ends on its own. An unlocked console that never relocks is a standing presence grant, and
 * with CONSOLE_WRITE's authority being presence it is a standing grant on the AP, the trust key and the baseline.
 * Five minutes of no input, because the case that matters is the person who walks away without typing anything. */
static uint64_t s_last_line_ms;
#ifdef HB_HOST_BUILD
/* (Q640, closed): the session seam ages the clock, not the timestamp. It used to backdate s_last_line_ms, which
 * cannot work on a machine that has not been up for the age being asked for - the hook clamped to 1,
 * a timestamp a moment ago, and the session read as fresh. The suite then measured the host's uptime
 * instead of the timeout, and went red on any host up for less than five minutes. */
static uint64_t s_clock_skew_ms;
#endif
static uint64_t console_now_ms(void)
{
#ifdef HB_HOST_BUILD
    return (uint64_t)(esp_timer_get_time() / 1000) + s_clock_skew_ms;
#else
    return (uint64_t)(esp_timer_get_time() / 1000);
#endif
}
static void console_session_end(void)
{
    if (!s_unlocked) return;
    s_unlocked = false;
    /* Presence ends with the session, not after it: the two clocks are different - this one bounds the session,
     * the lock's window bounds presence - and the tighter one wins. */
    hb_lock_presence_clear();
}
#ifdef HB_HOST_BUILD
/* A host seam, named: a suite cannot sit still for five minutes to watch a session end. It moves the
 * console's clock forward, which is what actually happens on a device and what the timeout measures. */
void hb_console_session_age_for_test(uint32_t ms) { s_clock_skew_ms += (uint64_t)ms; }
#endif
/* The boot state the surface was chosen from, kept so help() can say which recovery this
 * is. Before it, the recovery help told everyone their manifest disowned the image - on a
 * device that never read one (Q121). */
static hb_boot_state_t s_boot_state;

/* ---------------------------------------------------------------- reads */

static void claims(void)
{
    for (size_t i = 0; i < HB_CLAIM_COUNT; i++) {
        char axes[128];
        printf("  %s  %-18s %-12s %s\n", hb_claims[i].id, hb_claims[i].text,
               hb_cap_state_name(hb_claim_state(&hb_claims[i])),
               hb_claim_axes(&hb_claims[i], axes, sizeof axes));
    }
}

/* ---------------------------------------------------------------- writes */

/* The arguments one write carries. Two strings is enough for every command here,
 * and a fixed buffer means no write path allocates from the console task. */
typedef struct {
    char a[40];
    char b[40];
} wargs_t;

/* Q386 closed: the proof read the RAM flag the PIN write had just assigned, so it could only confirm the
 * assignment - a store that dropped the write still reported the PIN as set and the device came back without
 * one. The observation is the store, and the effect's result is part of the proof so a refusal cannot read as
 * one. */
static hb_result_t body_lock_set(void *ctx, hb_effect_proof_t *p)
{
    wargs_t *w = (wargs_t *)ctx;
    const hb_result_t r = hb_lock_set(w->a);
    const bool held = hb_lock_store_is_set();
    char v[40];
    snprintf(v, sizeof v, "store_lock_is_set=%d", held ? 1 : 0);
    hb_effect_proof_set(p, r == HB_OK && held, "read-back", v);
    return r;
}

/* The card erase, as a body: the decision is the console's (presence, through HB_EFFECT_ERASE) and this is what runs
 * once the gate has allowed it. The proof is the count of files that went and whether any was left - a partial erase
 * reported as success is the failure this exists to make impossible. */
static hb_result_t body_card_erase(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    unsigned removed = 0;
    const hb_result_t r = hb_card_erase(true, &removed);
    char v[64];
    snprintf(v, sizeof v, "%u file(s) removed, card %s", removed, hb_card_state_name(hb_card_state()));
    hb_effect_proof_set(p, r == HB_OK, "erase", v);
    return r;
}

static hb_result_t body_lock_clear(void *ctx, hb_effect_proof_t *p)
{
    wargs_t *w = (wargs_t *)ctx;
    /* Q386 closed: the store, not the RAM flag - and "already gone" is a true proof only when the store is
     * the thing that says so. */
    if (!hb_lock_store_is_set()) { hb_effect_proof_set(p, true, "read-back", "store_lock_is_set=0"); return HB_ERR_STATE; }
    if (!hb_lock_verify(w->a)) { hb_effect_proof_set(p, false, "read-back", "pin rejected, lock unchanged"); return HB_ERR_STATE; }
    const hb_result_t r = hb_lock_clear();
    const bool held = hb_lock_store_is_set();
    char v[40];
    snprintf(v, sizeof v, "store_lock_is_set=%d", held ? 1 : 0);
    hb_effect_proof_set(p, r == HB_OK && !held, "read-back", v);
    return r;
}

static hb_result_t body_join(void *ctx, hb_effect_proof_t *p)
{
    wargs_t *w = (wargs_t *)ctx;
    if (!w->a[0]) { hb_effect_proof_set(p, false, "no-argument", "ssid missing"); return HB_ERR_ARG; }
    const hb_result_t r = hb_netmgr_join(w->a, w->b[0] ? w->b : NULL);
    // Nothing on this device reads the association back yet, so the record says
    // the join was accepted and does not claim the link came up.
    hb_effect_proof_set(p, false, "no-read-back", r == HB_OK ? "join accepted, association not observed" : "join refused");
    return r;
}

/* The cable is the one channel a person has before the device can do anything, and
 * it is the channel they used to flash it. A token arrives here as hex, a line at a
 * time, because the console is line-based and a token is longer than a line: `token`
 * starts the receive, hex lines fill it, a line with a single dot ends it. It is not
 * a file write and must not become one - the destination is the token path, the cap
 * is what a token can be, and nothing that fails verification is written at all. */
static uint8_t s_token_rx[HB_TOKEN_MAX_LEN];
static size_t s_token_rx_len;
static bool s_token_rx_active;

static hb_result_t body_token_install(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    /* Verified and installed first: a file is a thing the device keeps, and a token
     * that did not verify is not kept. */
    const hb_result_t r = hb_scope_install_token(s_token_rx, s_token_rx_len);
    if (r != HB_OK) {
        hb_effect_proof_set(p, false, "console-token", hb_scope_last_refusal());
        return r;
    }
    const hb_scope_t *sc = hb_scope_current();
    char proof[96];
    snprintf(proof, sizeof proof, "console-serial token %s", sc && sc->token_id[0] ? sc->token_id : "installed");
    char path[128];
    snprintf(path, sizeof path, "%s/inbox/token.bin", hb_hal_storage_root());
    FILE *f = fopen(path, "wb");
    if (f) {
        fwrite(s_token_rx, 1, s_token_rx_len, f);
        fclose(f);
    } else {
        /* The scope is open either way; the copy the `scope <file>` command would read
         * is the part that failed, and the record says which of the two happened. */
        hb_effect_proof_set(p, true, "console-token", "installed from the serial console; inbox copy not written");
        return HB_OK;
    }
    hb_effect_proof_set(p, true, "console-token", proof);
    return HB_OK;
}

/* Q334: the console had no way to open a scope, so its write commands could never succeed on a
 * device - every gated effect needs an active, confirmed scope, and the only door to one is
 * hb_scope_install_token(). The Mission app walks it with a token file from the card; this is the
 * same function, not a second door, so the bench can reach the AP, the transfer page, a join and a
 * restart. The token is verified on the device before anything opens, and the record is written by
 * console_write() like every other write here, which is what makes the operator's later writes
 * attributable to the scope they were made under. */
static hb_result_t body_scope(void *ctx, hb_effect_proof_t *p)
{
    const char *path = (const char *)ctx;
    const hb_result_t r = hb_scope_install_token_file(path);
    hb_effect_proof_set(p, r == HB_OK, "token-verified",
                        r == HB_OK ? "scope opened from a token this device verified"
                                   : hb_scope_last_refusal());
    return r;
}

static hb_result_t body_reboot(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    // The restart is the effect, and nothing can read it back: the device is
    // gone before the record could be compared to it. The record says so rather
    // than treating the accepted call as evidence.
    hb_effect_proof_set(p, false, "no-read-back", "device restarts, nothing to observe after");
    return HB_OK;
}

/* One write: gate, run, record, and the gate's own reason when it refuses. The
 * effect is a parameter because a PIN change is not the same authority as
 * changing the network: it asks for a bit an operator can grant (Q04 closed). */
/* Q357: the console takes the class by name because a person types it; the record takes the value. An unknown
 * name is OPEN rather than a silent WPA2, and the usage line names the set so the typo is visible. */
static uint8_t sec_class(const char *name)
{
    if (!strcmp(name, "open")) return HB_CLASS_OPEN;
    if (!strcmp(name, "WEP")) return HB_CLASS_WEP;
    if (!strcmp(name, "WPA2-PSK")) return HB_CLASS_WPA2_PSK;
    if (!strcmp(name, "WPA2-ent")) return HB_CLASS_WPA2_ENT;
    if (!strcmp(name, "WPA3-PSK")) return HB_CLASS_WPA3_PSK;
    if (!strcmp(name, "WPA3-trans")) return HB_CLASS_WPA3_PSK_TRANS;
    if (!strcmp(name, "WPA3-ent")) return HB_CLASS_WPA3_ENT;
    return HB_CLASS_OPEN;
}

/* Q399: hb_perm_revoke_all() was complete - it persists and it logs - and nothing called it, so the only way to
 * clear a grant was to flip every bit by hand. This is the body the gated write runs, so revoking everything
 * needs the same proof at the console as any other write. */
static hb_result_t body_perm_revoke_all(void *ctx, hb_effect_proof_t *proof)
{
    (void)ctx;
    (void)proof;
    hb_perm_revoke_all();
    return HB_OK;
}

/* N1: the other half of the same write. The console could take every grant away and could not give one, so a device
 * with no Settings row for a bit had no way to grant it at all - and the Wi-Fi join and the access point need
 * HB_PERM_NET_CONFIG, which the page did not list. The bit is carried in ctx as the mask hb_perm_from_name resolved. */
static hb_result_t body_perm_grant(void *ctx, hb_effect_proof_t *proof)
{
    (void)proof;
    const uint32_t bit = (uint32_t)(uintptr_t)ctx;
    return hb_perm_grant(bit);
}

/* Q333: a write command is refused until someone at this console has proved they hold the PIN.
 * With no PIN set there is nothing to prove, and the refusal says which of the two it is.
 *
 * Q361 closed: this check lives here rather than inside the gate call below, because it is not a gate
 * question - the gate asks whether the device may do this, and the PIN asks whether the person
 * holding the lead is the owner. One command changed state without passing through the gate
 * (`detect reset`), and while the check sat inside the gate call it skipped the PIN too, so a
 * serial lead on a locked device cleared the detection tables and the baseline with no presence
 * proof. The check is now a helper that every state-changing console command calls, gated or not,
 * and the one that cannot call the gate calls this before it acts. */
static bool console_pin_ok(void)
{
    if (hb_lock_is_set() && !s_unlocked) {
        printf("refused: the console is locked - unlock <pin> first\n");
        return false;
    }
    /* Q586 closed: the person at the lead has proved presence by unlocking, and the gate reads that proof from the lock
     * rather than from this function's word. */
    hb_lock_presence_note();
    return true;
}

#ifdef HB_HOST_BUILD
/* Q373 closed/Q386 closed: a suite has to read the proof flag the record carries, not a second copy of the decision. The
 * proof lives inside hb_effect.c once the run returns, so it is copied out as the body hands it back. Host
 * builds only: the device keeps the plain body call below. */
static hb_effect_proof_t s_last_proof;
typedef struct { hb_effect_body_fn body; void *ctx; } proof_capture_t;

static hb_result_t proof_capture(void *c, hb_effect_proof_t *p)
{
    proof_capture_t *k = (proof_capture_t *)c;
    const hb_result_t r = k->body(k->ctx, p);
    s_last_proof = *p;
    return r;
}

bool hb_console_last_proved(void) { return s_last_proof.proved; }
const char *hb_console_last_proof_value(void) { return s_last_proof.value; }
#endif

static bool console_write_effect(const char *name, hb_effect_t eff, hb_authority_t authority,
                                hb_effect_body_fn body, void *ctx)
{
    if (!console_pin_ok()) return false;
    char source[48];
    snprintf(source, sizeof source, "console:%s", name);
    hb_gate_decision_t d = HB_GATE_ALLOW;
#ifdef HB_HOST_BUILD
    proof_capture_t cap = { body, ctx };
    const hb_result_t r = hb_effect_run_gated(eff, 0, authority, source, proof_capture, &cap, &d);
#else
    const hb_result_t r = hb_effect_run_gated(eff, 0, authority, source, body, ctx, &d);
#endif
    if (d != HB_GATE_ALLOW) {
        /* The decision name is already the sentence the operator reads ("refused: no valid scope token"), and this
         * prefixed a second "refused: " onto it. Item 9b: one refusal, said once. */
        printf("%s\n", hb_gate_decision_name(d));
        return false;
    }
    if (r != HB_OK) {
        /* Item 9b: this printed "<name>: failed (<code>)", so `scope <file>` with a bad token printed a number while
         * the verifier's sentence - "signature does not verify" - sat in the proof the effect had already been given.
         * The proof's value is the body's own words for what it observed, so it is what the operator reads. */
        /* Q837: the line says which of the two reasons it printed. Without the marker the output is the same whether
         * the console reached the effect's own proof or fell back to the result's name, and where the two coincide - a
         * body whose proof value is the word "failed" and a result whose name is the same word - neither a person nor a
         * check can tell them apart. "[proof]" is the effect's read-back; "[code]" is the fallback. */
        const hb_effect_proof_t *pf = hb_effect_last_proof();
        if (pf != NULL && pf->value[0] != 0) printf("%s: failed (%d): %s [proof]\n", name, (int)r, pf->value);
        else printf("%s: failed (%d): %s [code]\n", name, (int)r, hb_result_name(r));
        return false;
    }
    return true;
}

static bool console_write(const char *name, hb_effect_body_fn body, void *ctx)
{
    return console_write_effect(name, HB_EFFECT_CONSOLE_WRITE, HB_AUTH_NONE, body, ctx);
}

/* The two console commands whose authority is the person at the lead rather than an engagement call
 * console_write_effect() with HB_AUTH_NONE directly, and not through a wrapper: a wrapper is an indirection a
 * checker cannot follow, and check_effects.py said so within a minute of it existing (method rule 8). The gate
 * re-derives the presence from the lock, not from the call site's word (Q586 closed). */

/* Row 11p: the install path's refusal says "Replacing the trusted key is a separate action, from Settings or the
 * console", so the console has to have it. The key is read from inbox/trust.pem on the card, the same file the
 * first-use screen reads, so the operator compares one fingerprint in one place. The key id is typed because the
 * console has no token to read it from; a wrong id fails later at the token check, which names the id it needs.
 * hb_trust_replace() refuses with no reason and writes its chain record before it touches the store, and the
 * gated write records the elevation (D37). The proof is the store read back: the fingerprint it now holds is the
 * fingerprint of the file, not the return code. */
struct trust_args { uint32_t key_id; const char *reason; bool reached; };

static hb_result_t body_trust_replace(void *ctx, hb_effect_proof_t *p)
{
    struct trust_args *a = ctx;
    char path[160];
    static char pem[900];
    snprintf(path, sizeof path, "%s/inbox/trust.pem", hb_hal_storage_root());
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(pem, 1, sizeof pem - 1, f) : 0;
    if (f) fclose(f);
    if (!n) {
        hb_effect_proof_set(p, false, "no-key", "inbox/trust.pem is missing or empty, nothing replaced");
        return HB_ERR_ARG;
    }
    pem[n] = 0;
    a->reached = true;
    const hb_result_t r = hb_trust_replace(a->key_id, pem, a->reason);
    char want[HB_TRUST_FP_HEX + 1] = "";
    const bool held = r == HB_OK && hb_trust_fingerprint_of(pem, want) == HB_OK &&
                      !strcmp(hb_trust_fingerprint(), want);
    hb_effect_proof_set(p, held, "read-back", held ? "store holds the fingerprint of trust.pem" : hb_trust_last_refusal());
    return r;
}

/* Row 5b: the checkpoint writer had no caller. The device does not sign its own head - the station does - so the
 * finished blob arrives on the card in inbox/ and the operator says when to file it. There is no timer: a timer
 * writes with no witness and can land mid power cut, and a checkpoint the device made up would attest to nothing.
 * The writer refuses a blob this build cannot read, refuses with no case open, and writes through a temporary name
 * and a rename, so an unwritable card leaves the checkpoint that was there. Its sentence is printed. The proof is
 * the file read back and compared to the bytes handed over. */
struct ckpt_args { const char *name; char why[192]; };

static hb_result_t body_checkpoint(void *ctx, hb_effect_proof_t *p)
{
    struct ckpt_args *a = ctx;
    static uint8_t blob[HB_CKPT_ALG1_TOTAL + 1];   /* one over, so a longer file is seen as longer */
    char path[160];
    snprintf(path, sizeof path, "%s/inbox/%s", hb_hal_storage_root(), a->name);
    FILE *f = fopen(path, "rb");
    const size_t n = f ? fread(blob, 1, sizeof blob, f) : 0;
    if (f) fclose(f);
    if (!n) {
        snprintf(a->why, sizeof a->why, "inbox/%s is missing or empty", a->name);
        hb_effect_proof_set(p, false, "no-blob", "nothing filed");
        return HB_ERR_ARG;
    }
    const hb_result_t r = hb_evidence_checkpoint_write(blob, n, a->why, sizeof a->why);
    bool same = false;
    if (r == HB_OK) {
        char fin[200];
        static uint8_t back[HB_CKPT_ALG1_TOTAL + 1];
        snprintf(fin, sizeof fin, "%s/cases/%s/chain.sig", hb_hal_storage_root(), hb_evidence_case());
        FILE *g = fopen(fin, "rb");
        const size_t bn = g ? fread(back, 1, sizeof back, g) : 0;
        if (g) fclose(g);
        same = bn == n && !memcmp(back, blob, n);
    }
    hb_effect_proof_set(p, same, "read-back", same ? "chain.sig holds the bytes handed over" : "nothing filed");
    return r;
}

/* ---------------------------------------------------------------- dispatch */

/* Item 33: the press that begins a real case. The id is generated here and never taken from the person typing -
 * `case begin [name]` generates and starts, `case attach <id> [name]` selects a case that already exists. An id typed
 * to start something new is how two cases end up sharing a number, or one carries a typo, and both are discovered at
 * the worst moment. The name is optional and short: it is for a human reading a list later, and a case with no name
 * is not broken. */
struct case_begin_args { const char *attach; const char *name; bool unverified; };

static hb_result_t body_case_begin(void *ctx, hb_effect_proof_t *proof)
{
    (void)proof;
    const struct case_begin_args *a = ctx;
    if (a->attach) {
        /* The labelled override: the operator has been told the chain cannot be vouched for and is opening the case
         * anyway. The record carries that it was opened this way, with the verifier's sentence, so a case read off
         * the card says how it was opened rather than looking like every other one. */
        if (a->unverified) return hb_evidence_case_begin_unverified(a->attach, a->name,
                                                                   "opened by the operator on an unverified chain");
        return hb_evidence_case_begin(a->attach, a->name);
    }
    return hb_evidence_case_new(a->name);
}

static void run(char *line)
{
    /* Q587 closed: the session ends on its own, before anything is read. */
    {
        const uint64_t now = console_now_ms();
        if (s_unlocked && s_last_line_ms && now > s_last_line_ms &&
            now - s_last_line_ms > HB_CONSOLE_SESSION_MS) {
            console_session_end();
            printf("locked: no input for %u minutes, so the session ended\n",
                   (unsigned)(HB_CONSOLE_SESSION_MS / 60000u));
        }
        s_last_line_ms = now;
    }
    // Trim, then split on the first space: the rest of the line is the argument,
    // so a PIN is never interpreted as a format or a flag.
    while (*line == ' ') line++;
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' ')) line[--n] = 0;
    if (!n) return;
    char *arg = strchr(line, ' ');
    if (arg) { *arg = 0; arg++; while (*arg == ' ') arg++; }

    /* Receiving a token over the cable: every line is hex until a line that is a
     * single dot, and a bad line ends the receive rather than keeping half of it. */
    if (s_token_rx_active) {
        if (!strcmp(line, ".")) {
            s_token_rx_active = false;
            if (s_token_rx_len == 0) { printf("token: nothing was received\n"); return; }
            console_write("token", body_token_install, NULL);
            return;
        }
        if (!hb_scope_hex_append(line, s_token_rx, &s_token_rx_len, sizeof s_token_rx)) {
            s_token_rx_active = false;
            s_token_rx_len = 0;
            printf("token: refused - hex only, whole bytes, and at most %u bytes; nothing was installed\n",
                   (unsigned)sizeof s_token_rx);
            return;
        }
        printf("token: %u of %u bytes\n", (unsigned)s_token_rx_len, (unsigned)sizeof s_token_rx);
        return;
    }

    // Reads first: they are available in both surfaces and none of them changes
    // anything.
    /* The read-only commands live in their own unit so a suite can run them without linking the
     * radio, detect, baseline and event modules the effectful commands need. Same functions, same
     * order: this call sits where the two matches were. */
    if (hb_console_readonly(line, s_recovery, s_boot_state)) return;
    if (!strcmp(line, "verify")) {
        char why[160];
        hb_result_t vr = hb_evidence_verify(why, sizeof why);
        /* The chain code works hard to tell "your card lost a line" from "someone changed
         * your evidence", and the console threw the distinction away on the one surface an
         * operator reads (Q131). */
        const char *verdict = vr == HB_OK ? "chain ok (head signed)"
                            : vr == HB_ERR_CHAIN_ORDER ? "CHAIN SHORT (records intact, a record is missing from the index)"
                            : vr == HB_ERR_CHAIN_UNSIGNED ? "chain ok, UNVERIFIED (records agree; no signed head, so nothing says this device wrote them)"
                            : vr == HB_ERR_CHAIN_ROLLBACK ? "CHAIN ROLLED BACK (fewer records than the last count this device recorded)"
                            : vr == HB_ERR_NO_RECORDS ? "NOTHING RECORDED (this case has no chain and no index; nothing has been recorded for it)"
                            : vr == HB_ERR_CHAIN_LEGACY ? "CHAIN STATE IN THE CASE DIRECTORY (a rollback can remove it; it could not be moved)"
                            : vr == HB_ERR_CHAIN_NOCOUNT ? "NO RECORD COUNT (this device has no count for the case, so a rollback cannot be detected)"
                            : vr == HB_ERR_CHAIN_UNCHECKED ? "UNCHECKED (records agree and a signed head is on the card, but this device has no key for it - whoever holds the station key can check it)"
                            : vr == HB_ERR_CHAIN_UNLISTED ? "UNLISTED ARTIFACTS (something on the card no record names)"
                            : vr == HB_ERR_CHAIN_UNREADABLE ? "CHAIN STATE UNREADABLE (the state at the new path opened and could not be read; the copy in the case directory is still on the card)"
                            : vr == HB_ERR_IMAGE_HASH ? "CHAIN BROKEN (an artifact does not hash to its record)"
                            : "CHAIN BROKEN";
        char ro[112];
        if (hb_evidence_case_readonly(ro, sizeof ro))
            printf("case %s: READ-ONLY (%s)\n", hb_evidence_case(), ro);
        printf("case %s: %s (%s)\n", hb_evidence_case(), verdict, why);
        return;
    }
    if (!strcmp(line, "head")) {
        uint8_t head[HB_CHAIN_HASH_LEN];
        uint32_t cnt = 0;
        hb_evidence_chain_head(head, &cnt);
        char ro2[112];
        if (hb_evidence_case_readonly(ro2, sizeof ro2))
            printf("case %s: READ-ONLY (%s)\n", hb_evidence_case(), ro2);
        printf("case %s: %u records, head ", hb_evidence_case(), (unsigned)cnt);
        for (int i = 0; i < 8; i++) printf("%02x", head[i]);
        printf("...\n");
        return;
    }

    if (!strcmp(line, "claims")) { claims(); return; }
    /* Q407: the kill switch has to be reachable by the person holding the device, or it is a
     * function only a test can call. Kill is the safety direction and needs no permission; rearm
     * hands the radio back to features that asked for it, so it is behind the console lock.
     *
     * Neither takes a lease, and that is a decision rather than an omission. `radio kill` is the
     * safety direction: a kill that needed the holder's consent would not be a kill switch, and the
     * holder whose lease is the problem is exactly who would be asked. `radio rearm` hands the radio
     * back to whoever asks next; it grants nothing and drives no driver call, so a lease for it would
     * be a lease this arbiter never granted to a real holder - the thing the gate in hb_radio.c
     * refuses. The console therefore holds no slot, and `radio` with no argument reads the state
     * without touching the radio. */
    if (!strcmp(line, "radio")) {
        if (arg && !strncmp(arg, "kill", 4)) {
            const char *why = (arg[4] == ' ') ? arg + 5 : "console";
            hb_hal_radio_kill(why);
            printf("radio killed: %s\n", hb_hal_radio_kill_reason());
            return;
        }
        if (arg && !strcmp(arg, "rearm")) {
            if (hb_lock_is_set() && !s_unlocked) { printf("refused: the console is locked - unlock <pin> first\n"); return; }
            hb_hal_radio_rearm();
            printf("radio rearmed\n");
            return;
        }
        hb_blind_window_t w;
        const uint32_t nwin = hb_hal_radio_blind_count();
        printf("radio: %s%s, %lu refusals, %lu forged releases, %u blind window(s)\n",
               hb_hal_radio_owner()[0] ? hb_hal_radio_owner() : "free",
               hb_hal_radio_killed() ? " (KILLED)" : "",
               (unsigned long)hb_hal_radio_refusals(), (unsigned long)hb_hal_radio_forgeries(),
               (unsigned)nwin);
        for (uint32_t i = 0; i < nwin && i < HB_BLIND_MAX; i++) {
            if (!hb_hal_radio_blind_get(i, &w)) continue;
            if (w.end_ms == 0)
                printf("  window %lu: %s in %s from %lu ms, still open (%s)\n", (unsigned long)i,
                       w.holder, hb_radio_mode_name(w.mode), (unsigned long)w.start_ms, w.reason);
            else
                printf("  window %lu: %s in %s %lu ms, %s (%s)\n", (unsigned long)i, w.holder,
                       hb_radio_mode_name(w.mode), (unsigned long)(w.end_ms - w.start_ms),
                       w.unknown_end ? "closed at boot, end not measured" : "closed", w.reason);
        }
        return;
    }
    if (!strcmp(line, "time")) {
        printf("clock source %s, unix %lld\n", hb_time_source_str(), (long long)hb_time_unix());
        return;
    }
    /* Q189: the reset had no caller, so a baseline that filled up had no way back except a
     * reboot. This command is the way back; it changes RAM tables only - no pin, no radio,
     * no card write - which is why it sits with the reads rather than behind the gate. */
    if (!strcmp(line, "unlock")) {
        if (!hb_lock_is_set()) { s_unlocked = true; printf("no PIN is set: the writes are open\n"); return; }
        if (!arg || !arg[0]) { printf("usage: unlock <pin>\n"); return; }
        if (hb_lock_verify(arg)) { s_unlocked = true; printf("unlocked: the writes below are available for this session\n"); }
        else {
            /* Item 9b: "that is not the PIN (or the lockout is running)" tells the person two things and so tells them
             * nothing. The wait is already computable, so the sentence says which state the device is in - a wrong PIN
             * with tries left, or a lockout with a number of seconds on it. */
            const uint32_t wait = hb_lock_wait_s();
            if (wait) printf("refused: the lockout is running, %lu more second(s)\n", (unsigned long)wait);
            else printf("refused: that is not the PIN (%u tries left)\n", (unsigned)hb_lock_tries_left());
        }
        return;
    }
    if (!strcmp(line, "checkpoint")) {
        /* A bare file name in inbox/: a path that leaves it is refused here, before the gate. */
        if (!arg || !arg[0] || strchr(arg, '/') || strchr(arg, '\\') || strstr(arg, "..")) {
            printf("usage: checkpoint <file name in inbox/ on the card> (a station-signed head for the open case)\n");
            return;
        }
        struct ckpt_args ca = { arg, "" };
        if (console_write("checkpoint", body_checkpoint, &ca)) printf("checkpoint filed for case %s\n", hb_evidence_case());
        else if (ca.why[0]) printf("refused: %s\n", ca.why);
        return;
    }
    if (!strcmp(line, "trust")) {
        /* `trust replace <key id> <reason...>`: no reason, no key id or no such word is refused here, before the gate,
         * so a refused line leaves no elevation record for something that never ran. */
        char *id = NULL, *why = NULL;
        if (arg && !strncmp(arg, "replace ", 8)) {
            id = arg + 8; while (*id == ' ') id++;
            why = strchr(id, ' ');
            if (why) { *why++ = 0; while (*why == ' ') why++; }
        }
        char *end = NULL;
        const unsigned long kid = id ? strtoul(id, &end, 10) : 0;
        if (!id || !*id || *end || !why || !*why) {
            printf("usage: trust replace <key id> <reason> (the key is inbox/trust.pem on the card; a reason is required)\n");
            return;
        }
        struct trust_args ta = { (uint32_t)kid, why, false };
        if (console_write("trust", body_trust_replace, &ta))
            printf("trusted key replaced: %s\n", hb_trust_fingerprint());
        else if (ta.reached)
            printf("%s\n", hb_trust_last_refusal());
        return;
    }
    if (!strcmp(line, "token")) {
        /* The bootstrap the radio cannot provide: a device with no token has no scope,
         * and a join or an AP is a transmit that needs one - so the way in is the cable,
         * not the network. Same lock as every other write here (console_pin_ok), same
         * record path (console_write), and the `scope <file>` door stays for the day the
         * card path exists. */
        s_token_rx_len = 0;
        s_token_rx_active = true;
        printf("send the token as hex, one line or more; a line with a single . ends it\n");
        return;
    }
    if (!strcmp(line, "scope")) {
        if (!arg || !arg[0]) { printf("usage: scope <token file on the card>\n"); return; }
        if (console_write("scope", body_scope, arg)) {
            const hb_scope_t *sc = hb_scope_current();
            printf("scope %s: %s, effects 0x%08x\n", sc->id, sc->cidr,
                   (unsigned)hb_scope_token_effects());
        }
        return;
    }
    if (!strcmp(line, "detect") && arg && !strcmp(arg, "reset")) {
        /* Q325 closed/Q327 closed: this cleared the tables and wrote no record, while the help listed it under
         * "writes, gated by console write and recorded". It is not gated, because it changes RAM
         * tables only - no pin, no radio, no card write - so gating it would be a lock on nothing.
         * It is recorded, as what it is: an action that did not pass the gate, with the proof that
         * says why. The help line moved under its own heading in the same commit, so the console
         * stops vouching for a gate that was never asked.
         *
         * Q361 closed, two holes in that shape, both closed here. It skipped the PIN as well as the gate,
         * which was never the argument - the argument was that the gate has nothing to refuse, and
         * the PIN is a different question with a real answer, so it now asks console_pin_ok() like
         * every other state change. And it acted first and recorded second, through a writer that
         * returned nothing, so a failed evidence write left the tables cleared with no record: the
         * record is written first now and a record that cannot be written refuses the clear. For a
         * RAM-only effect that order is sound rather than optimistic - the clear cannot fail, and a
         * device that dies in the gap has rebooted, which clears the same tables. */
        if (!console_pin_ok()) return;
        hb_effect_proof_t proof;
        memset(&proof, 0, sizeof proof);
        hb_effect_proof_set(&proof, false, "no-gate", HB_NOGATE_RAM_ONLY);
        const hb_result_t rec = hb_effect_record_ungated(HB_EFFECT_CONSOLE_WRITE, 0,
                                                         "console:detect-reset", HB_OK, &proof);
        if (rec != HB_OK) {
            printf("refused: this action could not be recorded (%s) - nothing was cleared\n",
                   hb_result_name(rec));
            return;
        }
        hb_detect_reset();
        printf("detection tables cleared, baseline included\n");
        printf("recorded as NOT gated: this command writes no card, so there was no gate to ask.\n");
        return;
    }
    if (!strcmp(line, "detect") && arg && !strncmp(arg, "known", 5) && (arg[5] == 0 || arg[5] == ' ')) {
        const char *rest = arg + 5;
        while (*rest == ' ') rest++;
        if (!*rest) {
            /* The reader: which networks is this device choosing not to alert on. RAM only, so it is this boot's
             * answer, and the reply says so rather than letting the operator read it as a setting. */
            hb_baseline_entry_t e[16];
            const size_t n = hb_detect_baseline_list(e, 16);
            if (n == 0) printf("no networks marked known (the list is per boot; a mark does not survive a restart)\n");
            for (size_t i = 0; i < n; i++) {
                printf("  %.32s  %s  %02x:%02x:%02x:%02x:%02x:%02x\n", e[i].ssid,
                       hb_class_name((hb_sec_class_t)e[i].sec),
                       e[i].bssid[0], e[i].bssid[1], e[i].bssid[2], e[i].bssid[3], e[i].bssid[4], e[i].bssid[5]);
            }
            return;
        }
        /* detect known <ssid> <sec> <bssid> */
        char ssid[33], sec[20], bss[18];
        unsigned m[6];
        if (sscanf(rest, "%32s %19s %17s", ssid, sec, bss) != 3 ||
            sscanf(bss, "%x:%x:%x:%x:%x:%x", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) != 6) {
            printf("usage: detect known <ssid> <sec> <bssid>, sec one of open WEP WPA2-PSK WPA2-ent WPA3-PSK "
                   "WPA3-trans WPA3-ent\n");
            return;
        }
        uint8_t bssid[6] = { (uint8_t)m[0], (uint8_t)m[1], (uint8_t)m[2], (uint8_t)m[3], (uint8_t)m[4], (uint8_t)m[5] };
        hb_baseline_change_t c = { .ssid = ssid, .sec = sec_class(sec), .bssid = bssid, .forget = false };
        if (console_write_effect("detect-known", HB_EFFECT_BASELINE_SET, HB_AUTH_SCOPE_TOKEN, hb_baseline_body, &c))
            printf("marked %.32s known for this boot; recorded\n", ssid);
        return;
    }
    if (!strcmp(line, "detect") && arg && !strncmp(arg, "forget", 6) && (arg[6] == 0 || arg[6] == ' ')) {
        const char *rest = arg + 6;
        while (*rest == ' ') rest++;
        if (!*rest) { printf("usage: detect forget <ssid>\n"); return; }
        char ssid[33];
        /* The 18 Dec audit, item 7: "%32s" is a MINIMUM width in printf, so the name was padded to 32 characters with
         * leading spaces and never matched the entry it named - the operator read "failed: no such entry" about an entry
         * that was there. In scanf the same spec is a maximum; here the maximum is what was meant. */
        snprintf(ssid, sizeof ssid, "%.32s", rest);
        hb_baseline_change_t c = { .ssid = ssid, .sec = 0, .bssid = NULL, .forget = true };
        if (console_write_effect("detect-forget", HB_EFFECT_BASELINE_SET, HB_AUTH_SCOPE_TOKEN, hb_baseline_body, &c))
            printf("forgot %.32s; recorded\n", ssid);
        return;
    }
    if (!strcmp(line, "case") && arg &&
        (!strncmp(arg, "begin", 5) || !strncmp(arg, "attach", 6) || !strncmp(arg, "unverified", 10))) {
        /* Sixteen, not eight: "unverified" is ten characters and was cut to "unverif", so the override fell through
         * to the generated-id path and opened a case nobody asked for. */
        char word[16] = {0};
        const char *rest = arg;
        size_t k = 0;
        while (*rest && *rest != ' ' && k < sizeof word - 1) word[k++] = *rest++;
        while (*rest == ' ') rest++;
        struct case_begin_args a = { NULL, rest && rest[0] ? rest : NULL, false };
        char id[24] = {0};
        if (!strcmp(word, "attach") || !strcmp(word, "unverified")) {
            size_t m = 0;
            while (*rest && *rest != ' ' && m < sizeof id - 1) id[m++] = *rest++;
            while (*rest == ' ') rest++;
            if (!id[0]) {
                printf("usage: case %s <id> [name]\n", word);
                if (!strcmp(word, "unverified"))
                    printf("unverified opens the case although the chain cannot be vouched for; the record says so\n");
                return;
            }
            a.attach = id;
            a.name = rest && rest[0] ? rest : NULL;
            a.unverified = !strcmp(word, "unverified");
        }
        if (console_write(a.attach ? "case attach" : "case begin", body_case_begin, &a)) {
            printf("case %s: begun", hb_evidence_case());
            if (!a.attach) printf(" (the id is generated, never typed)");
            if (hb_evidence_case_readonly(NULL, 0)) printf(" - read-only: the chain does not agree with itself");
            printf("\n");
        } else if (hb_evidence_case_refusal()[0]) {
            /* The open checked the chain and refused. The verifier already said which link failed; a bare "failed"
             * would send the operator looking for a card problem that may not exist. */
            printf("case refused: %s\n", hb_evidence_case_refusal());
        }
        return;
    }
    if (!strcmp(line, "case")) {
        /* The state in its own words, not a case named "unassigned": a device that has never been told which case
         * this is says so, and the next line says how to leave the state. */
        if (!hb_evidence_case()[0]) {
            printf("no case is open, so what is recorded here is not yet filed under one\n");
            printf("case begin [name] begins one; the id is generated, never typed\n");
            return;
        }
        printf("case %s, %u artifacts\n", hb_evidence_case(), (unsigned)hb_evidence_count());
        /* How the case was opened, read from the record rather than from the flag in RAM: the card is what a reader
         * gets next year, and a case opened on an unverified chain has to say so wherever it is read. */
        {
            char path[160], buf[512] = {0};
            snprintf(path, sizeof path, "%s/cases/%s/case.json", hb_hal_storage_root(), hb_evidence_case());
            FILE *f = fopen(path, "rb");
            if (f != NULL) {
                const size_t n = fread(buf, 1, sizeof buf - 1, f);
                fclose(f);
                buf[n] = 0;
            }
            /* The note is cut at its closing quote: the record's JSON would otherwise print its own punctuation
             * at the end of the sentence. */
            char note[168] = "";
            const char *np = strstr(buf, "\"chain_note\":\"");
            if (np != NULL) {
                size_t k = 0;
                for (np += 14; np[k] && np[k] != '"' && k + 1 < sizeof note; k++) note[k] = np[k];
                note[k] = 0;
            }
            if (strstr(buf, "\"chain_verified\":false") != NULL) {
                printf("chain: NOT verified - %s\n", note[0] ? note : "no reason in the record");
            } else if (strstr(buf, "\"chain_verified\":null") != NULL) {
                /* D25: an empty case is neither verified nor refused, and the console used to call it verified. */
                printf("chain: nothing recorded yet - %s\n", note[0] ? note : "no reason in the record");
            } else if (buf[0]) {
                printf("chain: verified at the open%s%s\n", note[0] ? " - " : "", note);
            } else {
                printf("chain: the case record cannot be read; the device opened this one %s\n",
                       hb_evidence_case_chain_verified()
                           ? "on a chain it had vouched for"
                           : "on a chain it had NOT vouched for");
            }
        }
        return;
    }
    if (!strcmp(line, "manifest")) {
        char why[160];
        hb_boot_state_t st = hb_boot_trust_state(why, sizeof why);
        printf("manifest %s: %s\n", hb_boot_state_name(st), why);
        return;
    }
    if (!strcmp(line, "lock") && (!arg || !arg[0])) {
        /* Q587 closed: `lock` means lock. While a session is open it ends it, the same clear the timeout does; with
         * no session open there is nothing to end, so it answers the question a person asks when the console
         * is shut - is a PIN set, and how many tries are left. */
        if (s_unlocked) {
            console_session_end();
            printf("locked\n");
            return;
        }
        printf("lock %s, %u tries left, wait %lu s\n", hb_lock_is_set() ? "set" : "not set",
               (unsigned)hb_lock_tries_left(), (unsigned long)hb_lock_wait_s());
        return;
    }

    /* The rest of the reads are here, above the recovery block, because the comment
     * further up says reads are available in both surfaces and change nothing - and for
     * five of them the code said otherwise: on an UNVERIFIABLE device `manifest`, the one
     * command that says why the device will not verify, answered "not one of the commands
     * available here" (Q115). hb_boot_trust_state() is a cache read and a snprintf. */
    if (s_recovery) {
        if (!strcmp(line, "reboot")) {
            hb_effect_proof_t proof;
            memset(&proof, 0, sizeof proof);
            hb_effect_proof_set(&proof, false, "no-gate", HB_NOGATE_UNVERIFIED_BOOT);
            /* Q146: this used to write a CONSOLE_WRITE record with no gate call, so the
             * chain held an authorised-looking console write on a device whose boot state
             * would refuse one. It is recorded as what it is: an action that did not pass
             * the gate, because in recovery there is no gate to ask. */
            hb_effect_record_ungated(HB_EFFECT_CONSOLE_WRITE, 0, "recovery:reboot", HB_OK, &proof);
            printf("RECOVERY: this restart is recorded as NOT gated - the device could not\n"
                   "verify itself, so there was no gate to ask.\n");
            /* There is no other image. Nothing in this tree writes ota_1, there is no
             * esp_ota_* call anywhere, and the bootloader is not pointed at the second
             * slot: the device restarts the same image, re-runs the same check and comes
             * back to this console. The old line promised a fallback that does not exist,
             * in the one screen that exists for when the device is in trouble (Q114). */
            printf("RECOVERY: restarting. This image is the one that will boot again -\n"
                   "there is no second image to fall back to yet. If this image will not\n"
                   "verify, the fix is a flash from a workstation, not a reboot.\n");
            hb_sys_delay_ms(100);
#ifndef HB_HOST_BUILD
            esp_restart();
#else
            return;   /* the host suite does not restart the process it is running in */
#endif
        }
        // The command was typed *in* recovery; saying "not in recovery" told the person
        // the opposite of what was true (Q99).
        printf("recovery: '%s' is not one of the commands available here. Reads, verify,\n"
               "head and reboot are; this console is not the normal command set.\n", line);
        return;
    }

    // Writes.
    if (!strcmp(line, "perm") && arg && !strcmp(arg, "revoke-all")) {
        if (console_write("perm-revoke-all", body_perm_revoke_all, NULL)) printf("all permissions revoked\n");
        return;
    }
    /* N1: the grant. Without it the only permission write on the device was the revoke, so a capability the Settings
     * page does not offer could never be granted: the Wi-Fi join and the access point ask for HB_PERM_NET_CONFIG and
     * the page listed six bits without it. The name is resolved before the write, so a typo is answered here rather
     * than by a gate that cannot tell which bit was meant. */
    if (!strcmp(line, "perm") && arg && !strncmp(arg, "grant ", 6)) {
        uint32_t bit = 0;
        if (!hb_perm_from_name(arg + 6, &bit)) {
            printf("perm: no permission called '%.16s'. The names are storage-r, storage-w, net-read, net-config,\n"
                   "      rf, gpio, ir, nfc, sys-admin, rf-tx.\n", arg + 6);
        } else if (console_write("perm-grant", body_perm_grant, (void *)(uintptr_t)bit)) {
            printf("%s granted\n", hb_perm_name(bit));
        }
        return;
    }
    if (!strcmp(line, "lock")) {
        if (!strncmp(arg ? arg : "", "set ", 4)) {
            wargs_t w; memset(&w, 0, sizeof w);
            snprintf(w.a, sizeof w.a, "%.19s", arg + 4);
            if (console_write_effect("lock-set", HB_EFFECT_LOCK_SET, HB_AUTH_NONE, body_lock_set, &w)) printf("PIN set\n");
            /* The refusal is hb_lock_set's, not this branch's; this line only reads the
             * state after it failed and says what a person has to do instead (Q309 closed). */
            else if (hb_lock_is_set()) printf("no PIN was set: this device already has one. To change it,\nprove the old one first: lock clear <old pin>, then lock set <new pin>.\n");
        } else if (!strncmp(arg ? arg : "", "clear ", 6)) {
            wargs_t w; memset(&w, 0, sizeof w);
            snprintf(w.a, sizeof w.a, "%.19s", arg + 6);
            if (console_write_effect("lock-clear", HB_EFFECT_LOCK_SET, HB_AUTH_NONE, body_lock_clear, &w)) printf("PIN cleared\n");
        } else {
            printf("usage: lock [set <pin> | clear <pin>]\n");
        }
        return;
    }
    /* Item 25's erase, behind a yes: the word has to be typed. The authority is presence - a person at the device with
     * the console open - and the gate writes the record, so a wipe can never be read later as something that happened
     * by itself. */
    if (!strcmp(line, "card") && arg && !strcmp(arg, "erase")) {
        printf("card erase: this removes every file on the card and cannot be undone.\n"
               "Type it again with the word: card erase yes\n");
        return;
    }
    if (!strcmp(line, "card") && arg && !strcmp(arg, "erase yes")) {
        if (console_write_effect("card-erase", HB_EFFECT_ERASE, HB_AUTH_PRESENCE, body_card_erase, NULL))
            printf("card erased: the count is in the record the gate wrote for it\n");
        return;
    }
    if (!strcmp(line, "card") && (!arg || !arg[0])) {
        printf("card %s, %s\n", hb_card_state_name(hb_card_state()), hb_hal_storage_root());
        return;
    }
    if (!strcmp(line, "join")) {
        wargs_t w; memset(&w, 0, sizeof w);
        char *sp = arg ? strchr(arg, ' ') : NULL;
        if (sp) { *sp++ = 0; snprintf(w.b, sizeof w.b, "%.39s", sp); }
        snprintf(w.a, sizeof w.a, "%.39s", arg ? arg : "");
        if (console_write("join", body_join, &w)) printf("joining\n");
        return;
    }
    if (!strcmp(line, "ap")) {
        /* The token is not printed here. It is per-device and permanent (NVS ap_token),
         * and a serial capture is a durable copy of it; printing it on every AP start put
         * a permanent credential in every log anyone happened to be recording. It is one
         * command away, asked for by name, and the Settings screen is how an operator
         * normally reads it. */
        /* Q320 closed-adjacent: the "ap token" branch printed the device's permanent management token to
         * whatever was recording the serial line. The comment above says the token is not printed
         * here and that Settings is how an operator reads it - and then one branch printed it. The
         * command is gone, not hidden: a credential a serial capture keeps forever is not a
         * convenience. Settings shows it, on the device, to someone holding the device. */
        if (arg && !strcmp(arg, "on")) { if (console_write("ap-on", hb_netmgr_effect_ap_on, NULL))
            printf("ap up: %s (the token is on the Settings screen, not here)\n", hb_netmgr_ap_ssid()); }
        else if (arg && !strcmp(arg, "off")) { if (console_write("ap-off", hb_netmgr_effect_ap_off, NULL)) printf("ap down\n"); }
        else printf("ap is %s; usage: ap on|off\n", hb_netmgr_ap_running() ? "up" : "down");
        return;
    }
    if (!strcmp(line, "xfer")) {
        if (arg && !strcmp(arg, "on")) { if (console_write("xfer-on", hb_netmgr_effect_xfer_on, NULL)) printf("transfer on: token still required\n"); }
        else if (arg && !strcmp(arg, "off")) { if (console_write("xfer-off", hb_netmgr_effect_xfer_off, NULL)) printf("transfer off\n"); }
        else printf("transfer is %s; usage: xfer on|off\n", hb_netmgr_xfer_enabled() ? "on" : "off");
        return;
    }
    if (!strcmp(line, "reboot")) {
        if (console_write("reboot", body_reboot, NULL)) {
            printf("rebooting\n");
            hb_sys_delay_ms(100);
#ifndef HB_HOST_BUILD
            esp_restart();
#else
            return;   /* the host suite does not restart the process it is running in */
#endif
        }
        return;
    }
    printf("unknown command: %s (try help)\n", line);
}

#ifndef HB_HOST_BUILD
static void console_task(void *arg)
{
    (void)arg;
    char line[96];
    for (;;) {
        if (fgets(line, sizeof line, stdin)) run(line);
        else hb_sys_delay_ms(50);
    }
}

#endif

void hb_console_start(void)
{
    // The surface is decided once, from the boot decision the device already
    // made: a manifest that is present and disowns this image is the one case
    // where the device needs to be made bootable again, and the only case where
    // the normal command set is not offered.
    char why[160] = "";
    const hb_boot_state_t bs = hb_boot_trust_state(why, sizeof why);
    /* Three ways to land here, and the person is told which one. REFUSED: a manifest is
     * present and disowns this image. UNVERIFIABLE: the manifest is present but this
     * device holds no key to check it - that one used to keep the normal console while
     * every gated effect was refused, leaving a device that could not restart except by
     * pulling power (Q99). UNCHECKED: the volume did not mount, so no manifest was read -
     * and it landed here with no banner at all and a help line blaming a manifest the
     * device never saw (Q121). */
    s_recovery = hb_boot_requires_recovery(bs);
    s_boot_state = bs;
    if (bs == HB_BOOT_REFUSED)
        printf("\nRECOVERY CONSOLE: this device booted an image its own manifest disowns\n"
               "(%s). Only reads and a restart are available, and every action here is\n"
               "recorded as recovery. This is not the normal console.\n", why);
    else if (bs == HB_BOOT_UNVERIFIABLE)
        printf("\nRECOVERY CONSOLE: this device could not check the image it booted\n"
               "(%s). Only reads and a restart are available, and every action here is\n"
               "recorded as recovery. This is not the normal console.\n", why);
    else if (bs == HB_BOOT_UNCHECKED)
        /* No banner used to print here at all, so a device whose storage did not mount
         * dropped into a console that looked like the normal one and was not (Q121). */
        printf("\nRECOVERY CONSOLE: this device has not checked the image it booted\n"
               "(%s). The manifest could not be read, so nothing about this image is\n"
               "known. Only reads and a restart are available, and every action here is\n"
               "recorded as recovery. This is not the normal console.\n", why);

#ifndef HB_HOST_BUILD
    // The UART console needs its VFS driver for line input; without this fgets
    // returns immediately and the console spins.
    uart_vfs_dev_use_driver(UART_NUM_0);
    xTaskCreate(console_task, "console", 4096, NULL, 2, NULL);
#else
    /* Q333: on the host the console is fed a line at a time by hb_console_line(), so there is no
     * task and no UART. The surface decision above still runs, which is what the suite wants. */
#endif
}

#ifdef HB_HOST_BUILD
/* Q333: the line-in seam, host builds only. run() stays static on the device, because anything that
 * links the component could otherwise drive the console - a new surface created to test an old one.
 * The suite still reaches the real run(): this copies the line into a buffer run() may edit, the way
 * the console task does with fgets. */
void hb_console_line(const char *l)
{
    char buf[192];
    snprintf(buf, sizeof buf, "%s", l ? l : "");
    run(buf);
}
#endif
