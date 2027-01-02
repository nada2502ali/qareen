// The console's read-only commands: the ones an operator needs when the screen is gone and nothing
// needs to change. They live here, not in hb_console.c, because the effectful commands reach scope,
// tokens, permissions, the radio counters, detect, baseline, crypto and the event bus - so a suite
// that linked hb_console.c to test "info" linked nearly the whole product. These are the same
// functions the device runs, reached through this smaller entry; nothing here is a copy.
#include <stdio.h>
#include <string.h>
#include "hb_console_readonly.h"
#include "hb_versions.h"
#include "hb_sys.h"
#include "hb_boottrust.h"
#include "hb_lock.h"
#include "hb_claims.h"
#include "hb_effect.h"

static void help(bool recovery, hb_boot_state_t boot_state)
{
    printf("\nQareen console, fw %s\n", HB_FW_VERSION);
    if (recovery) {
        /* Which recovery, said per state. UNCHECKED is the third way to land here - the
         * storage volume did not mount, so no manifest was read - and it used to print the
         * REFUSED sentence, blaming a manifest the device never saw (Q121). */
        const char *why = boot_state == HB_BOOT_REFUSED
              ? "a manifest is present and disowns this image"
              : boot_state == HB_BOOT_UNVERIFIABLE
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
    printf("  card            the card as this boot sees it\n");
    printf("  radio           the arbiter: holder, refusals, forged releases, blind windows\n");
    printf("  the writes below are behind the PIN, when one is set:\n");
    printf("  unlock <pin>    unlock this session's writes; the lockout applies\n");
    printf("  recorded, not gated (it writes no card):\n");
    printf("  radio kill <why> stop the radio and every lease on it; recorded in the log\n");
    printf("  radio rearm     allow the radio again\n");
    printf("  detect reset    clear the detection tables and the baseline\n");
    printf("  writes, gated by %s and recorded:\n", hb_gate_effect_name(HB_EFFECT_CONSOLE_WRITE));
    printf("  scope <file>    open a scope from a signed token on the card\n");
    printf("  token           receive a signed token over this serial line (hex, then a line with .)\n");
    printf("  checkpoint <file>   file a station-signed head from inbox/ into the open case\n");
    printf("  trust replace <key id> <reason>   replace the trusted key with inbox/trust.pem; the reason is kept\n");
    printf("  lock set <pin>  set a 4-8 digit PIN, only when none is set\n");
    printf("  lock clear <pin> clear it, PIN required\n");
    printf("  change a PIN     lock clear <old pin>, then lock set <new pin>\n");
    /* Q399: the revoke-everything write, and the console's help lists every command the dispatch answers. */
    printf("  perm revoke-all clear every permission grant, PIN required\n");
    /* N1: the console could only take grants away. */
    printf("  perm grant <name>   grant one: storage-r, storage-w, net-read, net-config, rf, gpio, ir, nfc,\n"
           "                      sys-admin, rf-tx; PIN required\n");
    /* Item 33: the press that begins a real case. Under the gated heading because it goes through console_write -
     * it writes the store and the card - and the id is generated rather than typed. */
    printf("  case begin [name]   begin a case; the id is generated, never typed\n");
    printf("  case attach <id> [name]   select a case that already exists\n");
    printf("  join <ssid> [pass]   join a network\n");
    printf("  ap on|off       management access point (the token is on Settings)\n");
    printf("  xfer on|off     file transfer page (token still required)\n");
    printf("  reboot\n");
    /* Q357: the baseline is the one effect with no claim row and no capability bit, so its record is its only
     * control. These two are under a gated heading because they go through the gate - the baseline effect, not
     * the console-write effect - and the checker asserts that a command under a gated heading reaches the gate. */
    printf("  writes, gated by %s and recorded:\n", hb_gate_effect_name(HB_EFFECT_BASELINE_SET));
    /* Item 25's one destructive write: under its own gated heading, because the effect is the erase and not a console
     * write, and the word has to be typed twice - the first answer is the sentence, the second is the act. */
    printf("  writes, gated by %s and recorded:\n", hb_gate_effect_name(HB_EFFECT_ERASE));
    printf("  card erase      say what it would do; nothing is removed\n");
    printf("  card erase yes  remove every file on the card; cannot be undone\n");
    printf("  detect known    list the networks this device is told to ignore, for this boot\n");
    printf("  detect known <ssid> <sec> <bssid>   mark one known\n");
    printf("  detect forget <ssid>   forget one\n");
}

static void info(bool recovery)
{
    const hb_sys_state_t *st = hb_sys_state();
    char why[160] = "";
    const hb_boot_state_t bs = hb_boot_trust_state(why, sizeof why);
    printf("board      %s (%s)\n", st->board, st->profile);
    printf("device     %s\n", st->device_id);
    printf("firmware   %s  rules %s  parser %s\n", HB_FW_VERSION, HB_RULES_VERSION, HB_PARSER_VERSION);
    printf("boot       %s%s%s\n", hb_boot_state_name(bs), why[0] ? ": " : "", why);
    printf("console    %s\n", recovery ? "RECOVERY (not the normal command set)" : "normal");
    printf("uptime     %lu s\n", (unsigned long)st->uptime_s);
    printf("memory     %u%% used, %lu KB free internal, %lu KB low-water\n",
           (unsigned)st->ram_pct, (unsigned long)st->ram_free_kb, (unsigned long)st->heap_low_kb);
    printf("clock      %s (%s)\n", st->clock_set ? hb_sys_time_str() : "--", st->clock_src);
    printf("storage    %s\n", st->sd_ok ? "mounted" : "unavailable");
    /* Q735: the lock's state, in the three words it actually has. A store that will not read is not "no PIN" - it is a
     * device asking for a PIN it cannot check, and a console that printed "none" there would tell an operator the console
     * was open when it was not, or the reverse. */
    printf("lock       %s\n", hb_lock_store_unreadable() ? "store unreadable, asking for a PIN it cannot check"
                                                         : (hb_lock_is_set() ? "PIN set" : "none"));
    /* N7: the register has five states and this line printed four of them, so the nine ABSENT rows were counted
     * nowhere and the four numbers did not add up to the register. The size goes beside the buckets for the same
     * reason a sum is worth printing: a reader can check it, and a bucket that stops being counted shows up as a
     * total that no longer matches. */
    printf("claims     %u proven, %u unproven, %u unverified, %u refused, %u absent (of %u rows)\n",
           (unsigned)hb_claim_count_state(HB_CAP_PROVEN), (unsigned)hb_claim_count_state(HB_CAP_UNPROVEN),
           (unsigned)hb_claim_count_state(HB_CAP_UNVERIFIED), (unsigned)hb_claim_count_state(HB_CAP_REFUSED),
           (unsigned)hb_claim_count_state(HB_CAP_ABSENT), (unsigned)HB_CLAIM_COUNT);
}


bool hb_console_readonly(const char *line, bool recovery, hb_boot_state_t boot_state)
{
    if (line == NULL) return false;
    if (!strcmp(line, "help")) { help(recovery, boot_state); return true; }
    if (!strcmp(line, "info")) { info(recovery); return true; }
    return false;
}
