#include "hb_hal.h"
#include "hb_console.h"
#include "hb_sys.h"
#include "hb_claims.h"
#include "hb_lock.h"
#include "hb_perm.h"
#include "hb_scope.h"
#include "hb_time.h"
#include "hb_versions.h"
#include "hb_evidence.h"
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
/* The boot state the surface was chosen from, kept so help() can say which recovery this
 * is. Before it, the recovery help told everyone their manifest disowned the image - on a
 * device that never read one (Q121). */
static hb_boot_state_t s_boot_state;

/* ---------------------------------------------------------------- reads */

static void help(void)
{
    printf("\nQareen console, fw %s\n", HB_FW_VERSION);
    if (s_recovery) {
        /* Which recovery, said per state. UNCHECKED is the third way to land here - the
         * storage volume did not mount, so no manifest was read - and it used to print the
         * REFUSED sentence, blaming a manifest the device never saw (Q121). */
        const char *why = s_boot_state == HB_BOOT_REFUSED
              ? "a manifest is present and disowns this image"
              : s_boot_state == HB_BOOT_UNVERIFIABLE
              ? "the image could not be checked: no key this device holds"
              : "the image was not checked: the manifest could not be read";
        printf("  RECOVERY: reads and a restart only, because %s.\n", why);
        printf("  help            this list\n");
        printf("  info            board, uptime, memory, clock\n");
        printf("  manifest        the boot decision and its reason\n");
        printf("  verify          verify the evidence chain\n");
        printf("  head            evidence chain head\n");
        printf("  reboot          restart (this image again: no second image is written yet)\n");
        return;
    }
    printf("  reads, always available:\n");
    printf("  help            this list\n");
    printf("  info            board, uptime, memory, clock\n");
    printf("  claims          the claim register as the screens use it\n");
    printf("  time            clock and its source\n");
    printf("  case            evidence case\n");
    printf("  verify          verify the evidence chain\n");
    printf("  head            evidence chain head\n");
    printf("  manifest        the boot decision and its reason\n");
    printf("  lock            lock state\n");
    printf("  radio           the arbiter: holder, refusals, forged releases, blind windows\n");
    printf("  the writes below are behind the PIN, when one is set:\n");
    printf("  unlock <pin>    unlock this session's writes; the lockout applies\n");
    printf("  recorded, not gated (it writes no card):\n");
    printf("  radio kill <why> stop the radio and every lease on it; recorded in the log\n");
    printf("  radio rearm     allow the radio again\n");
    printf("  detect reset    clear the detection tables and the baseline\n");
    printf("  writes, gated by %s and recorded:\n", hb_gate_effect_name(HB_EFFECT_CONSOLE_WRITE));
    printf("  scope <file>    open a scope from a signed token on the card\n");
    printf("  lock set <pin>  set a 4-8 digit PIN, only when none is set\n");
    printf("  lock clear <pin> clear it, PIN required\n");
    printf("  change a PIN     lock clear <old pin>, then lock set <new pin>\n");
    /* Q399: the revoke-everything write, and the console's help lists every command the dispatch answers. */
    printf("  perm revoke-all clear every permission grant, PIN required\n");
    printf("  join <ssid> [pass]   join a network\n");
    printf("  ap on|off       management access point (the token is on Settings)\n");
    printf("  xfer on|off     file transfer page (token still required)\n");
    printf("  reboot\n");
    /* Q357: the baseline is the one effect with no claim row and no capability bit, so its record is its only
     * control. These two are under a gated heading because they go through the gate - the baseline effect, not
     * the console-write effect - and the checker asserts that a command under a gated heading reaches the gate. */
    printf("  reads, detection:\n");
    printf("  detect findings retained findings in the bounded record format\n");
    printf("  detect known    list the networks this device is told to ignore, for this boot\n");
    printf("  writes, gated by %s and recorded:\n", hb_gate_effect_name(HB_EFFECT_BASELINE_SET));
    printf("  detect known <ssid> <sec> <bssid>   mark one known\n");
    printf("  detect forget <ssid>   forget one\n");
}

static void info(void)
{
    const hb_sys_state_t *st = hb_sys_state();
    char why[160] = "";
    const hb_boot_state_t bs = hb_boot_trust_state(why, sizeof why);
    printf("board      %s (%s)\n", st->board, st->profile);
    printf("device     %s\n", st->device_id);
    printf("firmware   %s  rules %s  parser %s\n", HB_FW_VERSION, HB_RULES_VERSION, HB_PARSER_VERSION);
    printf("boot       %s%s%s\n", hb_boot_state_name(bs), why[0] ? ": " : "", why);
    printf("console    %s\n", s_recovery ? "RECOVERY (not the normal command set)" : "normal");
    printf("uptime     %lu s\n", (unsigned long)st->uptime_s);
    printf("memory     %u%% used, %lu KB free internal, %lu KB low-water\n",
           (unsigned)st->ram_pct, (unsigned long)st->ram_free_kb, (unsigned long)st->heap_low_kb);
    printf("clock      %s (%s)\n", st->clock_set ? hb_sys_time_str() : "--", st->clock_src);
    printf("storage    %s\n", st->sd_ok ? "mounted" : "unavailable");
    printf("claims     %u proven, %u unproven, %u unverified, %u refused\n",
           (unsigned)hb_claim_count_state(HB_CAP_PROVEN), (unsigned)hb_claim_count_state(HB_CAP_UNPROVEN),
           (unsigned)hb_claim_count_state(HB_CAP_UNVERIFIED), (unsigned)hb_claim_count_state(HB_CAP_REFUSED));
}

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

static hb_result_t body_lock_set(void *ctx, hb_effect_proof_t *p)
{
    wargs_t *w = (wargs_t *)ctx;
    const hb_result_t r = hb_lock_set(w->a);
    char v[40];
    snprintf(v, sizeof v, "lock_is_set=%d", hb_lock_is_set() ? 1 : 0);
    // The proof is the state read back after the write, not the return code.
    hb_effect_proof_set(p, r == HB_OK && hb_lock_is_set(), "read-back", v);
    return r;
}

static hb_result_t body_lock_clear(void *ctx, hb_effect_proof_t *p)
{
    wargs_t *w = (wargs_t *)ctx;
    if (!hb_lock_is_set()) { hb_effect_proof_set(p, true, "read-back", "lock_is_set=0"); return HB_ERR_STATE; }
    if (!hb_lock_verify(w->a)) { hb_effect_proof_set(p, false, "read-back", "pin rejected, lock unchanged"); return HB_ERR_STATE; }
    hb_lock_clear();
    char v[40];
    snprintf(v, sizeof v, "lock_is_set=%d", hb_lock_is_set() ? 1 : 0);
    hb_effect_proof_set(p, !hb_lock_is_set(), "read-back", v);
    return HB_OK;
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
 * changing the network: it asks for a bit an operator can grant (Q04). */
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
    if (!strcmp(name, "OWE")) return HB_CLASS_OWE;
    return HB_CLASS_UNKNOWN;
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

static bool console_write_effect(const char *name, hb_effect_t eff, hb_effect_body_fn body, void *ctx)
{
    /* Q333: a write command is refused until someone at this console has proved they hold the PIN.
     * With no PIN set there is nothing to prove, and the refusal says which of the two it is. */
    if (hb_lock_is_set() && !s_unlocked) {
        printf("refused: the console is locked - unlock <pin> first\n");
        return false;
    }
    char source[48];
    snprintf(source, sizeof source, "console:%s", name);
    hb_gate_decision_t d = HB_GATE_ALLOW;
    const hb_result_t r = hb_effect_run_gated(eff, 0, source, body, ctx, &d);
    if (d != HB_GATE_ALLOW) {
        printf("refused: %s\n", hb_gate_decision_name(d));
        return false;
    }
    if (r != HB_OK) { printf("%s: failed (%d)\n", name, (int)r); return false; }
    return true;
}

static bool console_write(const char *name, hb_effect_body_fn body, void *ctx)
{
    return console_write_effect(name, HB_EFFECT_CONSOLE_WRITE, body, ctx);
}

/* ---------------------------------------------------------------- dispatch */

static void run(char *line)
{
    // Trim, then split on the first space: the rest of the line is the argument,
    // so a PIN is never interpreted as a format or a flag.
    while (*line == ' ') line++;
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' ')) line[--n] = 0;
    if (!n) return;
    char *arg = strchr(line, ' ');
    if (arg) { *arg = 0; arg++; while (*arg == ' ') arg++; }

    // Reads first: they are available in both surfaces and none of them changes
    // anything.
    if (!strcmp(line, "help")) { help(); return; }
    if (!strcmp(line, "info")) { info(); return; }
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
        printf("case %s: %s (%s)\n", hb_evidence_case(), verdict, why);
        return;
    }
    if (!strcmp(line, "head")) {
        uint8_t head[HB_CHAIN_HASH_LEN];
        uint32_t cnt = 0;
        hb_evidence_chain_head(head, &cnt);
        printf("case %s: %u records, head ", hb_evidence_case(), (unsigned)cnt);
        for (int i = 0; i < 8; i++) printf("%02x", head[i]);
        printf("...\n");
        return;
    }

    if (!strcmp(line, "claims")) { claims(); return; }
    /* Q407: the kill switch has to be reachable by the person holding the device, or it is a
     * function only a test can call. Kill is the safety direction and needs no permission; rearm
     * hands the radio back to features that asked for it, so it is behind the console lock. */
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
        else printf("refused: that is not the PIN (or the lockout is running)\n");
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
    if (!strcmp(line, "detect") && arg && !strcmp(arg, "findings")) {
        char rec[3072];
        const size_t need = hb_detect_findings_format(rec, sizeof rec);
        fputs(rec, stdout);
        if (need >= sizeof rec)
            printf("findings record truncated: %lu bytes needed, %lu shown\n",
                   (unsigned long)need, (unsigned long)(sizeof rec - 1));
        return;
    }
    if (!strcmp(line, "detect") && arg && !strcmp(arg, "reset")) {
        /* Q325/Q327: this cleared the tables and wrote no record, while the help listed it under
         * "writes, gated by console write and recorded". It is not gated, because it changes RAM
         * tables only - no pin, no radio, no card write - so gating it would be a lock on nothing.
         * It is recorded, as what it is: an action that did not pass the gate, with the proof that
         * says why. The help line moved under its own heading in the same commit, so the console
         * stops vouching for a gate that was never asked. */
        hb_detect_reset();
        hb_effect_proof_t proof;
        memset(&proof, 0, sizeof proof);
        hb_effect_proof_set(&proof, false, "no-gate", HB_NOGATE_RAM_ONLY);
        hb_effect_record_ungated(HB_EFFECT_CONSOLE_WRITE, 0, "console:detect-reset", HB_OK, &proof);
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
        char tail = 0;
        if (sscanf(rest, "%32s %19s %17s %c", ssid, sec, bss, &tail) != 3 ||
            sscanf(bss, "%2x:%2x:%2x:%2x:%2x:%2x%c", &m[0], &m[1], &m[2],
                   &m[3], &m[4], &m[5], &tail) != 6 ||
            sec_class(sec) == HB_CLASS_UNKNOWN) {
            printf("usage: detect known <ssid> <sec> <bssid>, sec one of open WEP WPA2-PSK WPA2-ent WPA3-PSK "
                   "WPA3-trans WPA3-ent OWE\n");
            return;
        }
        uint8_t bssid[6] = { (uint8_t)m[0], (uint8_t)m[1], (uint8_t)m[2], (uint8_t)m[3], (uint8_t)m[4], (uint8_t)m[5] };
        hb_baseline_change_t c = { .ssid = ssid, .sec = sec_class(sec), .bssid = bssid, .forget = false };
        if (console_write_effect("detect-known", HB_EFFECT_BASELINE_SET, hb_baseline_body, &c))
            printf("marked %.32s known for this boot; recorded\n", ssid);
        return;
    }
    if (!strcmp(line, "detect") && arg && !strncmp(arg, "forget", 6) && (arg[6] == 0 || arg[6] == ' ')) {
        const char *rest = arg + 6;
        while (*rest == ' ') rest++;
        if (!*rest) { printf("usage: detect forget <ssid>\n"); return; }
        char ssid[33];
        snprintf(ssid, sizeof ssid, "%32s", rest);
        hb_baseline_change_t c = { .ssid = ssid, .sec = 0, .bssid = NULL, .forget = true };
        if (console_write_effect("detect-forget", HB_EFFECT_BASELINE_SET, hb_baseline_body, &c))
            printf("forgot %.32s; recorded\n", ssid);
        return;
    }
    if (!strcmp(line, "case")) {
        printf("case %s, %u artifacts\n", hb_evidence_case(), (unsigned)hb_evidence_count());
        return;
    }
    if (!strcmp(line, "manifest")) {
        char why[160];
        hb_boot_state_t st = hb_boot_trust_state(why, sizeof why);
        printf("manifest %s: %s\n", hb_boot_state_name(st), why);
        return;
    }
    if (!strcmp(line, "lock") && (!arg || !arg[0])) {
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
            hb_effect_proof_set(&proof, false, "no-read-back", "device restarts, nothing to observe after");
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
    if (!strcmp(line, "lock")) {
        if (!strncmp(arg ? arg : "", "set ", 4)) {
            wargs_t w; memset(&w, 0, sizeof w);
            snprintf(w.a, sizeof w.a, "%.19s", arg + 4);
            if (console_write_effect("lock-set", HB_EFFECT_LOCK_SET, body_lock_set, &w)) printf("PIN set\n");
            /* The refusal is hb_lock_set's, not this branch's; this line only reads the
             * state after it failed and says what a person has to do instead (Q309). */
            else if (hb_lock_is_set()) printf("no PIN was set: this device already has one. To change it,\nprove the old one first: lock clear <old pin>, then lock set <new pin>.\n");
        } else if (!strncmp(arg ? arg : "", "clear ", 6)) {
            wargs_t w; memset(&w, 0, sizeof w);
            snprintf(w.a, sizeof w.a, "%.19s", arg + 6);
            if (console_write_effect("lock-clear", HB_EFFECT_LOCK_SET, body_lock_clear, &w)) printf("PIN cleared\n");
        } else {
            printf("usage: lock [set <pin> | clear <pin>]\n");
        }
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
        /* Q320-adjacent: the "ap token" branch printed the device's permanent management token to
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
