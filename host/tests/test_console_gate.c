// deps: ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_console.c ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_console_readonly.c ../../components/qareen/src/core/hb_lock.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/interfaces/hb_radio.c ../tests/stub_hal.c ../tests/stub_sys_delay.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_card.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q333: the console's writes were open to anyone with a serial lead.
//
// The console starts before the UI does, so on a device left on a bench the serial line could change
// the network or restart the device without anyone proving they were the owner. The gate is the PIN,
// checked with hb_lock_verify() so the lockout applies, and it is raised by `unlock <pin>` for the
// session only.
//
// Both directions, the negative first in each pair: a write is refused while the console is locked,
// and the same write goes through after the right PIN. A wrong PIN is refused and leaves the console
// locked. With no PIN set there is nothing to prove, and the write goes through. `scope` is tested the
// same way, because it is a state change like the rest.
//
// What this cannot see: the effect record. hb_effect's recording path is device-only (record_decision()
// sits inside #ifndef HB_HOST_BUILD), so on the host the observable is whether the effect's body ran.
// That the console writes a record is asserted structurally instead - check_console.py requires every
// command under the gated heading to reach console_write(), and `scope` is under it.
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "hb_console.h"
#include "hb_lock.h"
#include "hb_evidence.h"
#include "hb_scope.h"
#include "hb_boottrust.h"
#include "hb_scope.h"
#include "hb_token.h"
#include "hb_sys.h"
#include "hb_time.h"
#include "hb_perm.h"
#include "hb_gate.h"
#include "hb_trust.h"
#include "hb_config.h"
#include "hb_ckpt.h"
#include "hb_chain.h"
#include "hb_detect.h"

static int s_pass, s_fail;
static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

/* The one thing the write path touches that this suite cares about: did the AP come up. */
/* The console's other dependencies, stubbed: this suite is about the gate, not about the boot
 * decision or the token check, and a test that links half the component to ask one question hides
 * which of them refused. */
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn) { (void)why; (void)wn; return (hb_boot_state_t)0; }
const char *hb_boot_state_name(hb_boot_state_t s) { (void)s; return "ok"; }
bool hb_scope_active(void) { return false; }
bool hb_scope_confirmed(void) { return false; }
/* The scope module is stubbed: this suite asks whether the console refused before the PIN and
 * recorded when it did not, not whether a token file verifies - that is hb_scope's own suite. */
static int s_scope_installs;
hb_result_t hb_scope_install_token_file(const char *p) { (void)p; s_scope_installs++; return HB_OK; }
/* The serial-token door: this suite asks whether the console refuses a bad line and
 * reaches the install once on a good one, not whether hex decodes - that is
 * hb_scope's own suite, where hb_scope_hex_append is tested against the real one. */
static int s_token_installs;
static size_t s_token_len;
static bool hexdigit(char x)
{
    return (x >= '0' && x <= '9') || (x >= 'a' && x <= 'f') || (x >= 'A' && x <= 'F');
}
bool hb_scope_hex_append(const char *hex, uint8_t *buf, size_t *len, size_t cap)
{
    size_t n = *len;
    for (const char *p = hex; *p; p += 2) {
        if (!hexdigit(p[0]) || !p[1] || !hexdigit(p[1]) || n >= cap) return false;
        buf[n++] = (uint8_t)0xAA;
    }
    *len = n;
    return true;
}
hb_result_t hb_scope_install_token(const uint8_t *blob, size_t len)
{
    (void)blob;
    s_token_installs++;
    s_token_len = len;
    return HB_OK;
}
const char *hb_scope_last_refusal(void) { return "not a token"; }
const hb_scope_t *hb_scope_current(void) { static hb_scope_t s; return &s; }
uint32_t hb_scope_token_effects(void) { return 0; }
uint32_t hb_perm_granted(void) { return 0; }
/* N1: hb_console.c resolves a permission name before it writes the grant, and this suite stubs the store. */
bool hb_perm_from_name(const char *n, uint32_t *o) { (void)n; (void)o; return false; }
const char *hb_perm_name(uint32_t b) { (void)b; return "stubbed"; }
hb_result_t hb_perm_grant(uint32_t m) { (void)m; return HB_OK; }
/* The gate itself is stubbed to allow: this suite asks whether the console asked for the PIN, not
 * whether the device's scope token is valid - that is the gate's own suite. With the real gate in
 * the link every write stops at "no valid scope token" and the console's refusal is untestable. */
/* Q399: the console now has a revoke-all write, so its body calls this. The suite measures the gate, not the
 * permission store, one function of which it already fakes. */
void hb_perm_revoke_all(void) { }

/* Q588: the REAL gate. It used to be stubbed to ALLOW here with the reason written beside it - the real one
 * refuses every local write with no valid scope token - so this suite had never run the gate the device runs.
 * The ten refusals that came out of converting it are Q589 closed, and with CONSOLE_WRITE at presence it is green. */
hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e, uint32_t ip_be,
                                  int64_t now_unix, hb_clock_t clock)
{
    (void)t; (void)e; (void)ip_be; (void)now_unix; (void)clock;
    return HB_TOKEN_OK;
}
const hb_sys_state_t *hb_sys_state(void) { static hb_sys_state_t st; return &st; }
const char *hb_sys_time_str(void) { return "--:--"; }
hb_clock_t hb_time_clock(void) { return HB_CLOCK_UNSET; }
void vTaskDelay(uint32_t t) { (void)t; }

static int s_ap_on_calls;
hb_result_t hb_netmgr_effect_ap_on(void) { s_ap_on_calls++; return HB_OK; }
hb_result_t hb_netmgr_effect_ap_off(void) { return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_on(void) { return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_off(void) { return HB_OK; }
const char *hb_netmgr_ap_ssid(void) { return "hb-test"; }
const char *hb_netmgr_token(void) { return "tok"; }
bool hb_netmgr_ap_running(void) { return s_ap_on_calls > 0; }
bool hb_netmgr_xfer_enabled(void) { return false; }
hb_result_t hb_netmgr_join(const char *ssid, const char *pass) { (void)ssid; (void)pass; return HB_OK; }


/* Item 9b: a sentence is checked by reading it. stdout is captured around one console line, so the assertion is about
 * what the operator would have seen rather than about the branch that produced it. */
static char s_said[1024];
static const char *console_says(const char *line)
{
    char path[128];
    snprintf(path, sizeof path, "/tmp/hb-console-said-%ld.txt", (long)getpid());
    fflush(stdout);
    const int saved = dup(1);
    FILE *cap = freopen(path, "w", stdout);
    if (cap == NULL) { s_said[0] = 0; return s_said; }
    hb_console_line(line);
    fflush(stdout);
    dup2(saved, 1);
    close(saved);
    FILE *r = fopen(path, "r");
    s_said[0] = 0;
    if (r != NULL) {
        size_t n = fread(s_said, 1, sizeof s_said - 1, r);
        s_said[n] = 0;
        fclose(r);
    }
    remove(path);
    return s_said;
}

int main(void)
{
    const char *root = "/tmp/hb-console-gate";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    hb_evidence_init();

    /* No PIN: the writes are open, and the console says so rather than pretending to check. */
    hb_console_line("ap on");
    check("with no PIN set, ap on goes through", s_ap_on_calls == 1, true);

    {
        /* The serial-token door: the bootstrap a device with no scope has, because a join
         * and an AP are transmits and both need one. A bad line ends the receive with
         * nothing installed; a good one installs exactly once, with the bytes received.
         * This runs before a PIN is set, because the door is a console write like any
         * other and the PIN cases below lock it. */
        s_token_installs = 0;
        s_token_len = 0;
        const char *start = console_says("token");
        check("token starts a receive and says how to end it", strstr(start, "single .") != NULL, true);
        const char *bad = console_says("zz");
        check("a line that is not hex ends the receive", strstr(bad, "refused") != NULL, true);
        check("and installs nothing", s_token_installs == 0, true);
        hb_console_line(".");
        check("and the receive is over, so the dot does not install", s_token_installs == 0, true);

        console_says("token");
        console_says("aabbccdd");
        console_says(".");
        check("a good token installs once", s_token_installs == 1, true);
        check("with the bytes that were sent", s_token_len == 4, true);
    }

    /* A PIN, and the same command is refused before anyone proves it. */
    check("a PIN can be set", hb_lock_set("1234") == HB_OK, true);
    s_ap_on_calls = 0;
    hb_console_line("ap on");
    check("locked: ap on is refused", s_ap_on_calls == 0, true);

    /* A wrong PIN does not unlock - and item 9b's sentence is the thing being checked here, not the effect: the
     * console used to say "that is not the PIN (or the lockout is running)", which tells the person two things and so
     * tells them nothing. The sentence is read from what the console printed, by capturing stdout around the line. */
    hb_console_line("unlock 9999");
    hb_console_line("ap on");
    check("a wrong PIN leaves the console locked", s_ap_on_calls == 0, true);
    /* Q361 closed: `detect reset` is the one state change that does not pass through the gate, and while the
     * PIN check lived inside console_write_effect() it skipped the PIN with the gate: a serial lead on a
     * locked device cleared the detection tables and the baseline with no presence proof. Negative
     * first - the baseline is the table the twin rule needs, so a mark in it is the thing the clear
     * destroys. This vector drives the console, not the gate, so it does not depend on a token.
     *
     * The shape it cannot see: the record-before-act order. The host build has no card, so
     * hb_effect_record_ungated() answers HB_OK here and the refusal path (a record that cannot be
     * written) is unreachable off the device - it is stated in the code rather than pinned here. */
    {
        static const uint8_t bssid[6] = { 0x10, 0x10, 0x10, 0x10, 0x10, 0x11 };
        check("a baseline mark can be made for the probe", hb_detect_baseline_add("probe-net", HB_SEC_WPA2, bssid), true);
        const size_t before = hb_detect_baseline_count();
        check("the probe mark is in the baseline", before, 1);
        hb_console_line("detect reset");
        check("locked: detect reset does not clear the baseline", hb_detect_baseline_count(), before);
    }

    /* Q334: `scope` is a state change like any other, so it is refused while locked and recorded
     * when it runs. The record is what makes the writes that follow attributable to the scope. */
    hb_console_line("scope /tmp/no-such-token.bin");
    check("locked: scope never reaches the body", s_scope_installs == 0, true);

    /* Row 11p: locked, the trust replacement never reaches the store. */
    /* Row 11p: locked, the trust command is refused like every write; the replacement itself is below. */

    /* The right PIN unlocks this session. */
    hb_console_line("unlock 1234");
    hb_console_line("ap on");
    check("after the right PIN, ap on goes through", s_ap_on_calls == 1, true);

    hb_console_line("scope /tmp/no-such-token.bin");
    check("unlocked: scope reaches the write path", s_scope_installs == 1, true);

    /* Q361 closed, the other direction: unlocked, the same command does clear the tables. Without this the
     * check above would pass on a console where `detect reset` never works at all. */
    hb_console_line("detect reset");
    check("unlocked: detect reset clears the baseline", hb_detect_baseline_count(), 0);


    /* Row 11p: the trusted key can be replaced from the console, with the real store and the real chain.
     * Negative first. Every refusal below leaves the key the device already trusts untouched. */
    {
        const char *inbox = "/tmp/hb-console-gate/inbox";
        char cmd2[200];
        snprintf(cmd2, sizeof cmd2, "mkdir -p %s/../cases/c1/captures && rm -f %s/trust.pem", inbox, inbox);
        if (system(cmd2) != 0) return 1;
        hb_console_line("case begin trust");
        (void)hb_trust_init();
        check("trust: the device starts with no trusted key", hb_trust_state() == HB_TRUST_UNPROVISIONED, true);
        if (system("printf KEY-A > /tmp/hb-console-gate/inbox/trust.pem") != 0) return 1;
        hb_console_line("trust replace 7 no key is trusted yet");
        check("trust: replace on a device with no trusted key is refused", hb_trust_state() == HB_TRUST_UNPROVISIONED, true);
        const hb_result_t offered = hb_trust_offer(7, "KEY-A", true);
        if (offered != HB_OK) printf("  (offer: %d, %s)\n", (int)offered, hb_trust_last_refusal());
        check("trust: first use is the offer path, not this one", offered == HB_OK, true);
        char fp_a[HB_TRUST_FP_HEX + 1];
        snprintf(fp_a, sizeof fp_a, "%s", hb_trust_fingerprint());
        if (system("printf KEY-B > /tmp/hb-console-gate/inbox/trust.pem") != 0) return 1;
        hb_console_line("trust replace 7");
        hb_console_line("trust replace x rotated");
        hb_console_line("trust replace 8 ");
        check("trust: no reason or a bad id leaves the old key", strcmp(hb_trust_fingerprint(), fp_a) == 0, true);
        if (system("rm -f /tmp/hb-console-gate/inbox/trust.pem") != 0) return 1;
        hb_console_line("trust replace 7 key file missing");
        check("trust: no key file leaves the old key", strcmp(hb_trust_fingerprint(), fp_a) == 0, true);
        if (system("printf KEY-B > /tmp/hb-console-gate/inbox/trust.pem") != 0) return 1;
        hb_console_line("trust replace 7 signing key rotated by owner");
        check("trust: a full line replaces the key", strcmp(hb_trust_fingerprint(), fp_a) != 0, true);
        char want[HB_TRUST_FP_HEX + 1];
        check("trust: and the key held is the card file's", hb_trust_fingerprint_of("KEY-B", want) == HB_OK && strcmp(hb_trust_fingerprint(), want) == 0, true);
        check("trust: a restart still trusts it (the chain record names it)", hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_TRUSTED, true);
    }


    /* Row 5b: the checkpoint writer had no caller. The device does not sign its own head, so the station's blob
     * comes in on the card and the operator says when to file it. Negative first: nothing is on the card, a path
     * out of inbox/, a blob this build cannot read, and a locked console all leave no chain.sig behind. */
    {
        char sig[256];
        snprintf(sig, sizeof sig, "/tmp/hb-console-gate/cases/%s/chain.sig", hb_evidence_case());
        hb_console_line("checkpoint ck.bin");
        check("checkpoint: no file on the card writes nothing", access(sig, F_OK) != 0, true);
        if (system("printf 'not a checkpoint' > /tmp/hb-console-gate/inbox/ck.bin") != 0) return 1;
        hb_console_line("checkpoint ck.bin");
        check("checkpoint: a blob this build cannot read writes nothing", access(sig, F_OK) != 0, true);
        hb_console_line("checkpoint ../ck.bin");
        check("checkpoint: a path out of inbox/ is refused", access(sig, F_OK) != 0, true);
        uint8_t b[HB_CKPT_ALG1_TOTAL];
        memset(b, 0, sizeof b);
        memcpy(b + HB_CKPT_OFF_MAGIC, "QRCK", HB_CKPT_MAGIC_LEN);
        memset(b + HB_CKPT_OFF_HEAD, 0x5A, HB_CKPT_HEAD_LEN);
        b[HB_CKPT_OFF_VERSION] = HB_CKPT_VERSION;
        b[HB_CKPT_OFF_KEY_ID] = 7;
        b[HB_CKPT_OFF_ALG] = HB_CKPT_ALG_RSA3072_SHA256;
        b[HB_CKPT_OFF_SIGLEN] = (uint8_t)(HB_CKPT_ALG1_SIG_LEN & 0xff);
        b[HB_CKPT_OFF_SIGLEN + 1] = (uint8_t)(HB_CKPT_ALG1_SIG_LEN >> 8);
        FILE *cf = fopen("/tmp/hb-console-gate/inbox/ck.bin", "wb");
        if (!cf) return 1;
        fwrite(b, 1, sizeof b, cf);
        fclose(cf);
        hb_console_line("checkpoint ck.bin");
        check("checkpoint: a readable blob over a head this device does not hold is not filed", access(sig, F_OK) != 0, true);
        uint8_t head[HB_CHAIN_HASH_LEN];
        uint32_t cnt = 0;
        hb_evidence_chain_head(head, &cnt);
        memcpy(b + HB_CKPT_OFF_HEAD, head, HB_CHAIN_HASH_LEN);
        cf = fopen("/tmp/hb-console-gate/inbox/ck.bin", "wb");
        if (!cf) return 1;
        fwrite(b, 1, sizeof b, cf);
        fclose(cf);
        hb_console_line("checkpoint ck.bin");
        check("checkpoint: a readable blob over this device's head is filed in the open case", access(sig, F_OK) == 0, true);
    }

    /* Q587 closed: the session ends on its own. An unlocked console refreshes presence on every state-changing
     * command, so a session that never ended would be a standing presence grant on the AP, the trust key
     * and the baseline. Negative first: age the session past the timeout and the next write is refused,
     * and the proof of presence the lock was carrying went with it. */
    {
        /* Both directions of the same clock: a session still inside the timeout writes, and one past it
         * does not. Without the first line the expiry check would pass on a seam that expires everything. */
        const int ap_fresh = s_ap_on_calls;
        hb_console_session_age_for_test(HB_CONSOLE_SESSION_MS - 1000);
        hb_console_line("ap on");
        check("Q587 closed: a session inside the timeout still writes", s_ap_on_calls == ap_fresh + 1, true);
        const int ap_before = s_ap_on_calls;
        hb_console_session_age_for_test(HB_CONSOLE_SESSION_MS + 1000);
        hb_console_line("ap on");
        check("Q587 closed: a session idle past the timeout does not reach the write path", s_ap_on_calls == ap_before, true);
        check("Q587 closed: the session that ended took the presence proof with it",
              hb_lock_presence_proved(HB_LOCK_PRESENCE_WINDOW_MS), false);
        hb_console_line("unlock 1234");
        hb_console_line("ap on");
        check("Q587 closed: unlocking again starts a session that writes", s_ap_on_calls == ap_before + 1, true);
        hb_console_line("lock");
        hb_console_line("ap on");
        check("Q587 closed: a typed lock ends the session", s_ap_on_calls == ap_before + 1, true);
    }

    {
        /* Item 9b's third sentence: a body that fails prints the proof's own words. The fixture is the key the inbox
         * does not have - the proof says "inbox/trust.pem is missing or empty, nothing replaced", which cannot coincide
         * with the result's name, so the line tells the two paths apart. */
        (void)console_says("unlock 1234");
        /* The suite's own inbox has a key, so the failure needs the key gone: the fixture is the absence of the file,
         * which is the state a device with no trust anchor is in. */
        (void)remove("/tmp/hb-console-gate/inbox/trust.pem");
        const char *nokey = console_says("trust replace 1 the fixture has no key");
        printf("  (a failed body printed: %s", nokey[0] ? nokey : "(nothing)\n");
        check("a failed body prints the proof's own sentence",
              strstr(nokey, "inbox/trust.pem is missing or empty") != NULL, true);
        /* Q837: and the line says which of the two reasons it printed, so a proof value that happens to equal the
         * result's name is still distinguishable from the fallback. */
        check("and the line says the reason came from the proof", strstr(nokey, "[proof]") != NULL, true);
        check("not from the code's name", strstr(nokey, "[code]") == NULL, true);
    }

    {
        /* Copied, because console_says() answers from one static buffer: the second call overwrote the first and the
         * comparison below read the same sentence twice. */
        char said[1024];
        snprintf(said, sizeof said, "%s", console_says("unlock 0000"));
        check("a wrong PIN says which state it is: not the PIN", strncmp(said, "refused: that is not the PIN", 28) == 0, true);
        check("and it says how many tries are left", strstr(said, "tries left") != NULL, true);
        /* The lockout is the other state, and it is reached by exhausting the tries rather than by waiting: five wrong
         * verifications put the lock into its wait, and the console must say the wait and not the PIN. */
        for (int i = 0; i < HB_LOCK_MAX_TRIES; i++) (void)hb_lock_verify("0000");
        check("the tries are exhausted and the lockout is running", hb_lock_wait_s() > 0, true);
        const char *waiting = console_says("unlock 0000");
        check("a lockout says the lockout, not the PIN", strncmp(waiting, "refused: the lockout is running", 31) == 0, true);
        check("and it says how long", strstr(waiting, "second(s)") != NULL, true);
        check("the two states are different sentences", strcmp(said, waiting) != 0, true);
    }

    printf("test_console_gate: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
