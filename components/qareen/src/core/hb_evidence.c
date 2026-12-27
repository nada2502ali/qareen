#include <stdatomic.h>
#include "hb_evidence.h"
#include "hb_ckpt.h"
#include "hb_utf8.h"
#include "hb_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "hb_store.h"
#include "hb_record.h"
#include "hb_seal.h"
#include "hb_seal_key.h"
#include "hb_hal.h"
#include "hb_time.h"

/* The margin a record keeps in hand: enough for the metadata, the index line, the chain
 * state and one more record's worth of headroom, so the chain does not fail on the last
 * cluster while the log happily takes it (Q125). */
/* The margin lives in hb_evidence.h so the upload path can refuse before it eats it. */

static void hex(const uint8_t *in, size_t n, char *out, size_t on);

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <stdlib.h>
#include "mbedtls/sha256.h"
#include "esp_timer.h"
#include "hb_log.h"
#include "hb_hal.h"
#include "hb_scope.h"
#include "hb_config.h"
#include "hb_versions.h"
#include "hb_time.h"
#include "hb_chain.h"
#include "hb_crypto.h"

/* Q211: the buffers on the write path are sized from the facts they hold, not from numbers someone
 * picked, and the total is asserted at compile time. The defect this closes: the index line was a
 * bare 320 while it needed 207 - 192 of format plus rules-1 and parser-1 - so about 112 characters
 * of version growth would have taken its overflow branch and returned HB_ERR *after* the chain
 * record and the metadata had already landed. A chain record the index never names is a case
 * verify reports as a short index while every artifact in it is intact: the operator is told their
 * evidence is broken when it is only unnamed.
 *
 * Why the index line cannot be written before the chain record, which is the ordering question
 * underneath the defect: the line carries "n", the record's position in the chain, so it needs the
 * append to have happened. Writing it first would be the inverse defect - an index naming a record
 * no chain holds - and D8 says a record is complete only once it is listed, so the index stays last
 * and a late failure is unavoidable. The assertion below is the guard that makes it unreachable
 * for any reason but a failing card. */
#define HB_EVIDENCE_NAME_CAP 40u  /* char fname[]: 16 of stem, '-', 16 hex, ".json", NUL */
#define HB_EVIDENCE_SHA_CAP  65u  /* char sha[]: 64 hex digits and NUL */
/* The literal text of the index format, counted: {"file":" 9, ","sha256":" 12, ","n": 6, ,"ms": 6,
 * ,"rules":" 10, ","parser":" 12, "}\n 3. A field added to the format adds its width here; the
 * assertion under the declaration is what makes that compulsory rather than remembered. */
#define HB_EVIDENCE_INDEX_TEXT 58u
#define HB_EVIDENCE_INDEX_CAP                                                              \
    (HB_EVIDENCE_INDEX_TEXT + (HB_EVIDENCE_NAME_CAP - 1u) + (HB_EVIDENCE_SHA_CAP - 1u)      \
     + 10u /* uint32 in decimal */ + 20u /* unsigned long in decimal, 32 or 64 bit */       \
     + (sizeof HB_RULES_VERSION - 1u) + (sizeof HB_PARSER_VERSION - 1u) + 1u /* NUL */)
_Static_assert(HB_EVIDENCE_INDEX_CAP <= HB_CHAIN_RECORD_MAX,
               "the index line must fit the record budget, or a record can be chained and never listed");

/* Empty until a case is opened. It used to start at HB_CASE_OLD_CONSTANT, which meant the module could not
 * represent "no case open" at all: a write before hb_evidence_init() targeted a case named CASE-0001, the mkdir for
 * its directory failed with ENOENT because nothing created it, and the caller was told "failed" with no sentence
 * about a case. The module was guarded by a side effect of a call nobody made. The constant stays - hb_evidence_init()
 * still falls back to it when a case id cannot be generated - it just is not the initial state any more. */
static char s_case[24];
/* The case is open and the device will not file anything into it. Entered at an open whose chain state disagrees with
 * the chain the device holds, and mid-case at the write that noticed. Deliberately not a refusal to open: the operator
 * is not locked out of their own evidence, and the transfer path and the console keep reading. */
static bool s_case_ro;
static char s_ro_why[96];
/* Queue item 2: the unit this build is running on, as the HAL reports it. Empty until init. */
static char s_unit[20];
/* The constant every unit shipped with before item 2. A store that still holds it is treated as unassigned,
 * so a unit that has run the previous build stops sharing an id with every other unit. */
#define HB_CASE_OLD_CONSTANT "CASE-0001"
static char s_case_name[40] = "unassigned";
static size_t s_count;
// The chain head and the number of records it covers. Loaded from the case
// directory on first use, saved after every append: a record that is written but
// not chained is the defect this exists to prevent, so a failed save fails the
// write.
static hb_chain_t s_chain;
static bool s_chain_loaded;
/* Q209 closed: true when the chain state was read from the old in-case location and could not be moved. */
static bool s_chain_legacy_only;
/* Q225 closed: the state at the new path opened and did not parse. Distinct from absent, because the code
 * that treated it as absent deleted the good copy in the case directory and then reported broken. */
static bool s_chain_unreadable;

/* Q331: one writer at a time, and a counter that says whether that is true.
 *
 * hb_evidence_write() has five callers (hb_app.c, hb_gate.c, hb_effect.c,
 * app_mission.c, hb_web.c) and no lock at all. Two of them on two tasks is enough to fork the
 * chain: both read the same head, both append a record over it, and chain_save() writes the
 * later one - so one record is orphaned and the next verify reports a break that no card
 * damage explains. Nothing on the glass would say which.
 *
 * Two things, because either alone can lie. The mutex is the exclusion: taken without waiting,
 * so a second writer is refused with HB_ERR_BUSY rather than parked on a task that may be
 * holding the card. The atomic counter is the fact: it counts writers inside the function, and
 * the function refuses when the count is already one. On the device the mutex is real; on the
 * host the FreeRTOS port returns pdTRUE unconditionally, so the counter is what the host test
 * measures - and what would catch a mutex that stopped working. */
static SemaphoreHandle_t s_write_lock;
static atomic_int s_in_flight;
static atomic_int s_in_flight_peak;

/* Every return inside the writer comes through here, so the counter and the lock are released
 * on the paths that refuse as well as the ones that succeed. A bare return after the prologue
 * is the defect this shape exists to make impossible; check_callers.py counts them. */
static hb_result_t evidence_done(hb_result_t r)
{
    atomic_fetch_sub(&s_in_flight, 1);
    if (s_write_lock) xSemaphoreGive(s_write_lock);
    return r;
}

/* Q134: the signature covers the head, and the record count lives in chain.json, unsigned
 * and inside the same directory. An attacker who keeps an old signed head with the old
 * index and the old artifacts has a case that is consistent AND authentic - just shorter -
 * and the only evidence that more records existed lived inside the directory that was
 * rolled back. So the high-water count is kept in NVS, outside that directory.
 * Be honest about what this buys: NVS makes a rollback detectable, it does not make one
 * impossible, and an operator who can write NVS as well as the card defeats it. The real
 * answer is a signed record count from the provisioning station when one exists; until
 * then, a chain that can be silently shortened is a chain whose length means nothing, and
 * on this device the length is the point. */
static void case_hw_key(char *out, size_t n)
{
    uint32_t h = 2166136261u;                 /* FNV-1a, so any case id fits NVS's 15 chars */
    for (const char *p = s_case; *p; p++) { h ^= (uint8_t)*p; h *= 16777619u; }
    snprintf(out, n, "ev_hw_%08x", (unsigned)h);
}

/* The high-water count, read and raised through one pair of functions: verify compares against
 * it and the writer raises it. Q207 raised it at write time, because verify-only meant a case
 * that was written and never verified had no count to compare against, and the first move of a
 * rollback is to delete the directory before anyone runs verify. */
static unsigned long case_hw_get(void)
{
    char hk[16], hv[16];
    case_hw_key(hk, sizeof hk);
    hb_config_get_str(hk, hv, sizeof hv, "0");
    return strtoul(hv, NULL, 10);
}

static hb_result_t case_hw_set(uint32_t n)
{
    char hk[16], nb[16];
    case_hw_key(hk, sizeof hk);
    snprintf(nb, sizeof nb, "%u", (unsigned)n);
    return hb_config_set_str(hk, nb);
}

static hb_result_t case_hw_raise(uint32_t n)
{
    if ((unsigned long)n <= case_hw_get()) return HB_OK;
    return case_hw_set(n);
}


/* Q207: the chain state used to live inside the case directory, so deleting that directory took
 * the count with it and verify's first branch ("no index, count 0, nothing to check") returned
 * HB_OK - the strongest verdict the product has, on a fresh boot, for a case that had been rolled
 * back. The state lives beside cases/ now, so removing a case leaves the count that says it
 * existed. What this buys, plainly: a rollback now has to remove two directories in the right
 * order instead of one, and the count in NVS (Q134) is what catches the second one. */
static void chain_path(char *out, size_t n)
{
    snprintf(out, n, "%s/chain/%s.json", hb_hal_storage_root(), s_case);
}

/* Cards written before Q207 carry chain.json inside the case directory. Read it once when the
 * new path is absent, so an existing case keeps verifying instead of reporting a rollback it
 * never had; the next write puts the state at the new path. */
static void chain_path_legacy(char *out, size_t n)
{
    snprintf(out, n, "%s/cases/%s/chain.json", hb_hal_storage_root(), s_case);
}

static hb_result_t chain_save(void);

static void chain_load(void)
{
    if (s_chain_loaded) return;
    hb_chain_init(&s_chain);
    /* Q225 closed: these describe the load that is about to run, not the card forever. Left set, the first
     * unreadable case made every later case report the same verdict - which is how the four checks
     * after this one in the suite failed on the first version of this fix. */
    s_chain_unreadable = false;
    s_chain_legacy_only = false;
    char p[112];
    chain_path(p, sizeof p);
    FILE *f = fopen(p, "rb");
    const bool from_new = (f != NULL);
    if (!f) {
        chain_path_legacy(p, sizeof p);
        f = fopen(p, "rb");
        if (f) s_chain_legacy_only = true;
    }
    bool parsed = false;
    if (f) {
        char buf[192] = {0};
        size_t got = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
        unsigned count = 0;
        char head[80] = {0};
        if (got && sscanf(buf, "{\"count\":%u,\"head\":\"%64[0-9a-f]\"", &count, head) == 2) {
            /* Q377 closed: parsed was set on the sscanf match alone, and the head loop below stops at the first
             * missing hex pair - so a file carrying "abcd" loaded as a head of abcd0000... and every later
             * comparison was against a head the file never carried, while CHAIN_UNREADABLE was unreachable.
             * The head is 64 hex characters or the state is unreadable: the length is checked before parsed
             * is set, and the bytes are written into the chain only when all 32 pairs are there. */
            uint8_t head_bytes[32] = {0};
            bool head_ok = true;
            for (int i = 0; i < 32; i++) {
                unsigned v = 0;
                if (!head[i * 2] || !head[i * 2 + 1] || sscanf(head + i * 2, "%2x", &v) != 1) { head_ok = false; break; }
                head_bytes[i] = (uint8_t)v;
            }
            if (head_ok) {
                parsed = true;
                s_chain.count = count;
                memcpy(s_chain.head, head_bytes, sizeof head_bytes);
            }
        }
    }
    s_chain_loaded = true;

    /* Q390 closed: the flag was set only for the state at the new path, so a legacy state inside the case directory that
     * opened and did not parse left it clear: the writer appended over an empty chain, saved a fresh state at the
     * new path and deleted the legacy copy, and the record returned HB_OK over a chain that was gone. An older
     * card takes this path, which is why it is the one that matters most. Both files are left where they are. */
    if (!parsed && (from_new || s_chain_legacy_only)) {
        /* Q225 closed: the file opened and did not parse. Treating that as "absent" removed the legacy copy
         * below on the strength of the open alone, so the only good copy of the chain went with it and
         * verify then said BROKEN about a card that still had a valid state on it. The legacy file is
         * left exactly where it is, and verify reports this state instead of absence. */
        s_chain_unreadable = true;
        HB_LOGE("evidence", "the chain state at %s opened and could not be read: %s", p,
                from_new ? "the copy in the case directory has not been touched"
                         : "it is left where it is and nothing is written over it");
    }
    if (from_new && parsed) {
        /* Q209 closed: the state at the new path is authoritative, so a legacy file left beside it is
         * only a rollback target - the fallback would prefer it the moment the primary is deleted,
         * which is exactly what a rollback does. It goes. */
        char lp[112];
        chain_path_legacy(lp, sizeof lp);
        if (remove(lp) == 0) {
            HB_LOGW("evidence", "removed the old chain state at %s: the state outside the case "
                    "directory is the one that counts", lp);
        }
    } else if (s_chain_legacy_only && !s_chain_unreadable) {
        /* A card written before Q209 closed keeps its state inside the case directory. Move it on the
         * first load - but only when it parsed (Q390 closed): migrating an unreadable legacy state is the
         * same overwrite the new-path branch refuses, one directory over.
         * first load rather than leaving two copies of the truth; if the move fails the card keeps
         * working from the old location and verify says so instead of falling back silently. */
        if (chain_save() == HB_OK) {
            char lp[112];
            chain_path_legacy(lp, sizeof lp);
            (void)remove(lp);
            s_chain_legacy_only = false;
        }
    }
}

/* A temp name derived only from its target means two writers open the same .part file, the
 * second truncates the first, and the loser's remove() can delete the winner's file before
 * its rename - a permanent chain mismatch with no power cut involved (Q130). The counter is
 * per boot and monotonic, which is all that is needed to keep two writers apart. */
static void tmp_name_for(char *out, size_t n, const char *target)
{
    static uint32_t s_seq;
    snprintf(out, n, "%s.part%lu", target, (unsigned long)(++s_seq));
}

/* The card is the only other witness to the chain, and this writer used to extend the chain it believed without
 * asking it. A state file edited behind a running device - a count moved, a head replaced - was overwritten by the
 * next save, and the record landed on top of a chain the device never had while every check on the path reported
 * success. So the state is read back before the record joins it.
 *
 * A file that is absent is not a disagreement: a case with no records has no state, and a state that will not parse
 * is chain_load()'s verdict to give, not this function's. Only a state that parses and says something else counts. */
static bool chain_agrees_with_card(unsigned want_count, const uint8_t want_head[32])
{
    char p[112];
    chain_path(p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) return true;
    char buf[160];
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    unsigned count = 0;
    char head[65] = {0};
    if (sscanf(buf, "{\"count\":%u,\"head\":\"%64[0-9a-f]\"", &count, head) != 2) return true;
    char mine[65];
    hex(want_head, 32, mine, sizeof mine);
    if (count == want_count && strcmp(head, mine) == 0) return true;
    HB_LOGE("evidence", "the chain on the card is not the chain this device holds: card %u/%s, device %u/%s",
            count, head, want_count, mine);
    return false;
}

/* Q548 closed: the chain state had its own copy of the durable-write sequence - temp, flush, fsync,
 * rename - and it stopped one step short of the artifact's: there was no directory sync after the
 * rename, so a power cut could leave the artifact and its metadata on the card with the chain
 * state reverted, and the next write then found more records than the chain covered and ended the
 * case for a reason this ordering created. The state now goes through the same function as the
 * artifact and the metadata, which is the end state the row asked for rather than a second copy of
 * the sequence with one more line in it. */
static hb_result_t write_artifact_atomic(const char *path, const void *data, size_t len);

static hb_result_t chain_save(void)
{
    char hexhead[65];
    hex(s_chain.head, 32, hexhead, sizeof hexhead);
    /* The bound is checked before the first effect, which is the mkdir below: a state that does not
     * fit must not leave a directory behind to say an attempt was made (check_guard_order's rule). */
    char buf[128];
    const int n = snprintf(buf, sizeof buf, "{\"count\":%u,\"head\":\"%s\"}\n",
                           (unsigned)s_chain.count, hexhead);
    if (n <= 0 || (size_t)n >= sizeof buf) { HB_LOGE("evidence", "chain state does not fit"); return HB_ERR_CAP; }
    char p[112], cdir[64];
    snprintf(cdir, sizeof(cdir), "%s/chain", hb_hal_storage_root());
    mkdir(cdir, 0777);
    chain_path(p, sizeof p);
    return write_artifact_atomic(p, buf, (size_t)n);
}

// Whole-file SHA-256, streamed: an artifact can be larger than a comfortable
// buffer and this runs on a handheld.
static hb_result_t hash_file(const char *path, char *out_hex, size_t on)
{
    FILE *f = fopen(path, "rb");
    if (!f) return HB_ERR_NO_HW;
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    /* Q376 closed: every one of these results was ignored, and ferror was never asked. A card read error then produced a
     * digest of the bytes that happened to arrive, which the verifier compared with the record's digest and reported
     * as a tamper claim - "does not hash to its record" - when the truth was that the reader failed. The bytes that
     * arrived are not the file, so a read that failed returns HB_ERR_CARD_READ and no digest at all. */
    int bad = mbedtls_sha256_starts(&ctx, 0) != 0;
    uint8_t buf[512];
    size_t got;
    while (!bad && (got = fread(buf, 1, sizeof buf, f)) > 0)
        if (mbedtls_sha256_update(&ctx, buf, got) != 0) bad = 1;
    if (ferror(f)) bad = 1;
    uint8_t digest[32];
    if (mbedtls_sha256_finish(&ctx, digest) != 0) bad = 1;
    mbedtls_sha256_free(&ctx);
    if (fclose(f) != 0) bad = 1;
    if (bad) { if (on) out_hex[0] = 0; return HB_ERR_CARD_READ; }
    hex(digest, 32, out_hex, on);
    return HB_OK;
}

/* How many engagements the card already holds. Used only to keep the sequence from going backwards after
 * NVS is erased: a card with cases on it is evidence that those ids were used. */
static uint32_t case_dir_count(void)
{
    char dir[64];
    snprintf(dir, sizeof dir, "%s/cases", hb_hal_storage_root());
    DIR *d = opendir(dir);
    if (!d) return 0;
    uint32_t n = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        n++;
    }
    closedir(d);
    return n;
}

/* The counter is the uniqueness source, so it only ever goes up. A stored value below what the card holds
 * is raised to the card's count, never lowered, and the next id is one above that. */
/* The namespace slot: fixed width, filled from identity when identity exists. Zeros today is the cheap place to
 * stand - two decks' cards will be read by one device, and a format that gains a prefix afterwards costs every case
 * already written. */
#define HB_CASE_NAMESPACE_NOW "00000000"

/* Q375 closed: the result of the write is the whole point of this function. The counter is the uniqueness source, so a
 * store that did not take the new number means the next case would be handed the number this one used - and the
 * caller used to be told the case had begun anyway, because the result was dropped on the floor here and the case
 * directory was created regardless. A caller that cannot raise the counter does not get a case. */
static hb_result_t case_seq_next(uint32_t *out)
{
    char v[16], nb[16];
    hb_config_get_str("case_seq", v, sizeof v, "0");
    unsigned long cur = strtoul(v, NULL, 10);
    const uint32_t dirs = case_dir_count();
    if (cur < (unsigned long)dirs) cur = dirs;
    const uint32_t n = (uint32_t)cur + 1;
    snprintf(nb, sizeof nb, "%u", (unsigned)n);
    const hb_result_t wr = hb_config_set_str("case_seq", nb);
    if (wr != HB_OK) {
        HB_LOGE("evidence", "case counter not raised: the store refused the write (%d)", (int)wr);
        return wr;
    }
    *out = n;
    return HB_OK;
}

hb_result_t hb_evidence_case_new(const char *name)
{
    uint32_t n = 0;
    const hb_result_t sr = case_seq_next(&n);
    if (sr != HB_OK) return sr;
    char id[sizeof s_case];
    /* Namespace then counter, as docs/DECISIONS.md decides. The namespace is a fixed-width field filled from the
     * device's identity when identity exists and from this constant today, so the format does not change when
     * identity lands and no case already written has to be renamed. The counter comes from case_seq_next(), which
     * lives in NVS and only ever goes up: it has to be monotonic across a reboot with the card out and the clock
     * unset, and NVS is the only one of the three that is true in that state. The date is not in the id at all -
     * a clock that has not been disciplined is not allowed to name a case, the same rule the records apply to
     * time_unix. */
    snprintf(id, sizeof id, "%s-%04u", HB_CASE_NAMESPACE_NOW, (unsigned)n);
    return hb_evidence_case_begin(id, name);
}

/* 11t: read three times, all inside this file's record writers. Nothing outside asks for it, so it
 * is not a public surface. */
static const char *unit_id(void) { return s_unit[0] ? s_unit : "QR-UNASSIGNED"; }

static void case_enter_readonly(const char *why)
{
    if (s_case_ro) return;
    s_case_ro = true;
    snprintf(s_ro_why, sizeof s_ro_why, "%s", why ? why : "the chain does not agree with itself");
    HB_LOGE("evidence", "case %s is open read-only: %s", s_case, s_ro_why);
}

bool hb_evidence_case_readonly(char *why, size_t wn)
{
    if (why && wn) snprintf(why, wn, "%s", s_ro_why);
    return s_case_ro;
}

hb_result_t hb_evidence_init(void)
{
    /* A restart does not inherit a refusal from a case that is no longer open. */
    s_case_ro = false;
    s_ro_why[0] = 0;
    snprintf(s_unit, sizeof s_unit, "%s", hb_hal_unit_id());
    hb_config_get_str("case", s_case, sizeof(s_case), "");
    /* No case, or the constant every unit used to share: that is "no case is open", which this module can now say.
     * It used to generate one named "unassigned" here, because nothing in any build called hb_evidence_case_begin() -
     * the stopgap that only needed a caller. The console's `case begin` is that caller now, so a device that has
     * never been told which case this is says so instead of inventing a name and filing the operator's evidence
     * under it. */
    if (strcmp(s_case, HB_CASE_OLD_CONSTANT) == 0) s_case[0] = 0;
    hb_config_get_str("case_name", s_case_name, sizeof(s_case_name), "");
    if (!s_case[0]) {
        s_case_name[0] = 0;
        HB_LOGI("evidence", "no case is open: records are refused until `case begin` names one");
    }
    s_count = 0;
    /* The open is where a chain edited while the device was off is caught. The read-back is the right question and
     * the full verify is not: verify() recomputes every record and re-hashes every artifact, which is a pass over the
     * card on every boot, and this only has to know whether the card's state is the chain the device just loaded. */
    chain_load();
    if (!chain_agrees_with_card(s_chain.count, s_chain.head))
        case_enter_readonly("the chain on the card is not the chain this device holds");
    return HB_OK;
}

/* Q375 closed: a case that did not reach the store is not a case. Both config writes and the package file's write were
 * discarded, so a device whose NVS refused the write said the new case had begun while the store still named the
 * previous one - and hb_evidence_init() reloads the case from that store at every boot, so the next boot filed
 * records under the case the screen had already left: artifact, metadata, chain record and index all agreeing and
 * all naming the wrong matter. This is the only failure in the register that cannot be undone later, which is why
 * the previous pair is put back rather than only reported. */
static hb_result_t case_begin_restore(const char *prev_case, const char *prev_name, const char *cpath,
                                      hb_result_t r)
{
    snprintf(s_case, sizeof(s_case), "%s", prev_case);
    snprintf(s_case_name, sizeof(s_case_name), "%s", prev_name);
    hb_chain_init(&s_chain);
    s_chain_loaded = false;
    s_count = 0;
    if (cpath && cpath[0]) (void)remove(cpath);
    HB_LOGE("evidence", "case refused: %s - the case in force is still %s", hb_result_name(r), s_case);
    return r;
}

/* Whether the case in force was opened on a verified chain, and the verifier's sentence when it was not. The record
 * on the card carries both; these are what the surfaces read without opening the file again. */
static bool s_case_chain_verified = true;
/* D25: a case with nothing recorded wrote "chain_verified":true beside the note that said nothing was recorded - the
 * field claiming the strongest thing it can while the sentence beside it said there was nothing to check. Three
 * answers now, and the package carries all three: true (read and agreed), false (read and disagreed), null (nothing to
 * read). */
static bool s_case_chain_empty = true;
static char s_case_chain_note[192];   /* the verifier's sentences are written up to 192 bytes */
bool hb_evidence_case_chain_verified(void) { return s_case_chain_verified; }

/* Why the last open was refused, in the verifier's own words. A refusal that only says "could not open a case"
 * leaves the operator guessing which link failed, and the answer exists at the moment of the refusal. */
static char s_case_refusal[192];
const char *hb_evidence_case_refusal(void) { return s_case_refusal; }

hb_result_t hb_evidence_case_begin(const char *case_id, const char *name)
{
    return hb_evidence_case_begin_unverified(case_id, name, NULL);
}

/* One explicit override, and it is the only way a case opens on a chain the device has not vouched for. The
 * record carries the fact and the reason, so a case read off the card next year says how it was opened; the flag is
 * not a screen-only mark. A NULL `why` is the ordinary path - the open is recorded as verified, which today means
 * the device did not have a chain verdict to contradict. */
hb_result_t hb_evidence_case_begin_unverified(const char *case_id, const char *name, const char *why)
{
    if (!case_id || !case_id[0]) return HB_ERR_ARG;
    char prev_case[24], prev_name[40];
    snprintf(prev_case, sizeof prev_case, "%s", s_case);
    snprintf(prev_name, sizeof prev_name, "%s", s_case_name);
    snprintf(s_case, sizeof(s_case), "%s", case_id);
    snprintf(s_case_name, sizeof(s_case_name), "%s", name ? name : "unassigned");
    /* Q207: the chain state is per case and was cached across a case change, so the next verify
     * answered with the previous case's count. Forget it here; chain_load reads the new case's
     * state on next use, which is also what a reboot does. */
    hb_chain_init(&s_chain);
    s_chain_loaded = false;
    s_count = 0;
    /* Beginning a different case is allowed while another is read-only, and it is the documented way out: the
     * condition is that nothing is filed into a case the device cannot vouch for, not that nothing is written at all.
     * The new case starts writable. */
    s_case_ro = false;
    s_ro_why[0] = 0;
    s_case_refusal[0] = 0;
    /* The open checks the chain it is about to file into, before anything on the card is touched: the package
     * write below truncates case.json, so a refusal after it would have damaged the case it refused to open. Every
     * verdict refuses except "nothing is recorded", which is the first open of a case rather than a failure. The
     * sentence is kept for the screen, and the labelled override above is the one way past a chain the device
     * cannot vouch for. */
    char vwhy[192] = "";
    hb_result_t chain_v = HB_OK;
    if (why == NULL || why[0] == 0) {
        const hb_result_t v = hb_evidence_verify(vwhy, sizeof vwhy);
        chain_v = v;
        if (v != HB_OK && v != HB_ERR_NO_RECORDS) {
            snprintf(s_case_refusal, sizeof s_case_refusal, "%s", vwhy);
            snprintf(s_case, sizeof(s_case), "%s", prev_case);
            snprintf(s_case_name, sizeof(s_case_name), "%s", prev_name);
            /* The cache now holds the chain of the case that was not opened, so it is dropped: the next reader
             * reloads the case in force instead of answering with the one that was refused. */
            hb_chain_init(&s_chain);
            s_chain_loaded = false;
            s_count = 0;
            HB_LOGE("evidence", "case refused: %s - the case in force is still %s", vwhy, s_case);
            return v;
        }
        /* A cache filled by the check is not the cache the next writer wants. The record writes below add to this
         * chain, and one loaded here would be a chain the open vouched for rather than one read when it was written
         * to. Dropped for the same reason a case change drops it. */
        hb_chain_init(&s_chain);
        s_chain_loaded = false;
        s_count = 0;
    }
    // The package declares its own versions once, at the top, so a reader does
    // not have to trust that every artifact came from the same build.
    char cpath[96];
    snprintf(cpath, sizeof(cpath), "%s/cases/%s/case.json", hb_hal_storage_root(), s_case);
    char cdir[64];
    snprintf(cdir, sizeof(cdir), "%s/cases/%s", hb_hal_storage_root(), s_case);
    mkdir(cdir, 0777);
    FILE *cf = fopen(cpath, "w");
    if (!cf) return case_begin_restore(prev_case, prev_name, cpath, HB_ERR);
    /* D25: "nothing is recorded" is neither a pass nor a failure, and it used to be written as a pass. */
    s_case_chain_verified = (why == NULL || why[0] == 0) && chain_v == HB_OK;
    s_case_chain_empty = (why == NULL || why[0] == 0) && chain_v == HB_ERR_NO_RECORDS;
    snprintf(s_case_chain_note, sizeof s_case_chain_note, "%s",
             (why == NULL || why[0] == 0) ? vwhy : why);
    const int wrote = fprintf(cf, "{\"case\":\"%s\",\"unit\":\"%s\",\"name\":\"%s\",\"rules\":\"%s\","
                    "\"parser\":\"%s\",\"fw\":\"%s\",\"anchor\":\"none\","
                    "\"chain_verified\":%s,\"chain_note\":\"%s\"}\n",
                s_case, unit_id(), s_case_name, HB_RULES_VERSION, HB_PARSER_VERSION,
                HB_FW_VERSION,
                s_case_chain_verified ? "true" : (s_case_chain_empty ? "null" : "false"),
                s_case_chain_note);
    bool pkg_ok = wrote > 0 && fflush(cf) == 0 && fsync(fileno(cf)) == 0;
    if (fclose(cf) != 0) pkg_ok = false;
    if (!pkg_ok) {
        HB_LOGE("evidence", "case refused: the package file %s could not be written", cpath);
        return case_begin_restore(prev_case, prev_name, cpath, HB_ERR);
    }
    /* The store is what the next boot reads, so it is written before the case is reported as begun. A failure
     * puts the previous pair back: a device that keeps filing under the case it can name is recoverable, a device
     * that files under a case the store does not name is not. */
    hb_result_t wr = hb_config_set_str("case", s_case);
    if (wr == HB_OK) wr = hb_config_set_str("case_name", s_case_name);
    if (wr != HB_OK) {
        const hb_result_t back1 = hb_config_set_str("case", prev_case);
        const hb_result_t back2 = hb_config_set_str("case_name", prev_name);
        if (back1 != HB_OK || back2 != HB_OK) {
            HB_LOGE("evidence", "case refused AND the previous case could not be put back (%d, %d): the store "
                    "and the screen now disagree and the next boot will file under %s",
                    (int)back1, (int)back2, prev_case);
        }
        return case_begin_restore(prev_case, prev_name, cpath, wr);
    }
    HB_LOGI("evidence", "case %s (%s)", s_case, s_case_name);
    return HB_OK;
}

const char *hb_evidence_case(void) { return s_case; }

static void hex(const uint8_t *in, size_t n, char *out, size_t on)
{
    static const char *d = "0123456789abcdef";
    size_t j = 0;
    for (size_t i = 0; i < n && j + 2 < on; i++) { out[j++] = d[in[i] >> 4]; out[j++] = d[in[i] & 0xF]; }
    out[j] = 0;
}

/* The artifact a metadata file names, as a full path. False when the file cannot be read or
 * does not carry a plain name: a metadata file that cannot say which artifact it describes is
 * not evidence that anything was recorded, and following a name with a separator in it would
 * let a metadata file point the writer anywhere on the card. */
static bool artifact_path_from_meta(const char *mpath, char *out, size_t on,
                                    char *name_out, size_t name_on)
{
    FILE *f = fopen(mpath, "rb");
    if (!f) return false;
    /* Q211: same budget as the writer, so a record the writer accepted is always fully readable. */
    char buf[HB_CHAIN_RECORD_MAX];
    uint8_t body[HB_CHAIN_RECORD_MAX];
    const size_t got = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[got] = 0;
    /* D137: the metadata on the card is a sealed record, so this reader opens it like the verifier does. A plaintext
     * file here is not a metadata record and says nothing about an artifact. */
    size_t blen = 0;
    uint32_t kid = 0;
    if (got == 0 || hb_record_accept((const uint8_t *)buf, got, body, sizeof body - 1, &blen, &kid) != HB_RECORD_OK)
        return false;
    body[blen] = 0;
    const char *k = strstr((const char *)body, "\"file\":\"");
    if (!k) return false;
    k += 8;
    const char *end = strchr(k, '"');
    if (!end || end == k) return false;
    const size_t n = (size_t)(end - k);
    char name[48];
    if (n >= sizeof name) return false;
    memcpy(name, k, n);
    name[n] = 0;
    if (strchr(name, '/') || strstr(name, "..")) return false;
    if (name_out && name_on) snprintf(name_out, name_on, "%s", name);
    snprintf(out, on, "%s/cases/%s/captures/%s", hb_hal_storage_root(), s_case, name);
    return true;
}

/* One write path for an artifact: temp, flush, fsync, rename, the directory entry synced, and
 * the bytes read back. A write that returned success is not a file that can be read, and a
 * power cut after the rename can lose the entry while the data stays (Q122). */
static hb_result_t write_artifact_atomic(const char *path, const void *data, size_t len)
{
    char tmp[176];
    tmp_name_for(tmp, sizeof tmp, path);
    FILE *f = fopen(tmp, "wb");
    if (!f) { HB_LOGE("evidence", "cannot open %s", tmp); return HB_ERR; }
    const size_t wrote = fwrite(data, 1, len, f);
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) {
        fclose(f); remove(tmp); HB_LOGE("evidence", "flush failed %s", tmp); return HB_ERR;
    }
    fclose(f);
    if (wrote != len) { remove(tmp); HB_LOGE("evidence", "short write %s", tmp); return HB_ERR; }
    if (rename(tmp, path) != 0) { remove(tmp); HB_LOGE("evidence", "rename failed %s", path); return HB_ERR; }
    hb_store_sync_dir(path);
    FILE *v = fopen(path, "rb");
    if (!v) { HB_LOGE("evidence", "read back failed %s", path); return HB_ERR; }
    uint8_t *back = (uint8_t *)malloc(len ? len : 1);
    const size_t got = back ? fread(back, 1, len, v) : 0;
    fclose(v);
    const bool same = back && got == len && memcmp(back, data, len) == 0;
    free(back);
    if (!same) { remove(path); HB_LOGE("evidence", "read back differs %s", path); return HB_ERR; }
    return HB_OK;
}

/* Q531 closed: one formatter for the metadata record, so the bound the pre-flight measures and the bytes the card
 * receives cannot drift apart. They had: the measurement passed a placeholder digest, a zero clock and no monotonic
 * value while the write passed the real ones, so a ten-digit epoch was measured as one character and the record that
 * "either happens completely or not at all" could be refused only after the artifact was already on the card - the
 * orphan Q126 exists to prevent. A second argument list is the defect; there is one now. */
static int meta_format(char *out, size_t cap, const char *file, size_t len, const char *sha,
                       const char *source_app, long time_unix, const char *time_source,
                       unsigned long long mono_ms, bool sealed)
{
    /* Q652 part 3: how this record is vouched for is a field inside the bytes the chain hashes, not a word a page adds
     * afterwards. "sealed" means a key on this device signed it; "none" means nothing did, and the reason is the fixed
     * word a reader can branch on. A record cannot be relabelled after the fact without breaking the chain. */
    return snprintf(out, cap,
                "{\"file\":\"%s\",\"bytes\":%u,\"sha256\":\"%s\",\"source\":\"%s\","
                "\"assessment\":\"%s\",\"unit\":\"%s\",\"case\":\"%s\","
                "\"time_unix\":%ld,\"time_source\":\"%s\","
                "\"monotonic_ms\":%llu,\"anchor\":\"none\",\"seal\":\"%s\"%s%s%s,"
                "\"rules\":\"%s\",\"parser\":\"%s\",\"fw\":\"%s\"}\n",
                file, (unsigned)len, sha, source_app ? source_app : "?",
                hb_scope_current()->id[0] ? hb_scope_current()->id : "none",
                unit_id(), s_case, time_unix, time_source, mono_ms,
                sealed ? "sealed" : "none",
                sealed ? "" : ",\"seal_why\":\"not provisioned\"",
                "", "",
                HB_RULES_VERSION, HB_PARSER_VERSION, HB_FW_VERSION);
}

hb_result_t hb_evidence_write(const char *filename, const void *data, size_t len,
                              const char *source_app, char *out_sha, size_t sha_len)
{
    /* Before the prologue, so nothing is held yet: this one returns directly. */
    if (!filename || !data || !hb_hal_storage_mounted()) return HB_ERR_NO_HW;
    /* Evidence belongs to a case. Before this, a write with no case open failed on the first mkdir because the case
     * directory did not exist - the right refusal arrived as the wrong sentence, and nothing in the tree asked the
     * question. Asked here, before the write lock is taken, so the refusal holds nothing. */
    if (!s_case[0]) {
        HB_LOGE("evidence", "%s not written: no case is open", filename);
        return HB_ERR_NOCASE;
    }
    /* Nothing is filed into a case the device cannot vouch for. Asked here, with the other refusals and before the
     * lock, so one check covers all five writers and the refusal holds nothing. */
    if (s_case_ro) {
        HB_LOGE("evidence", "%s not written: case %s is open read-only (%s)", filename, s_case, s_ro_why);
        return HB_ERR_READONLY;
    }

    /* Q331: taken without waiting. A second writer is refused, not parked. */
    if (!s_write_lock) s_write_lock = xSemaphoreCreateMutex();
    /* Nothing is held yet, so this returns directly: the refusal must not release a lock it
     * does not have, and must not decrement a count it never raised. */
    if (s_write_lock && xSemaphoreTake(s_write_lock, 0) != pdTRUE) return HB_ERR_BUSY;
    {
        const int now = atomic_fetch_add(&s_in_flight, 1) + 1;
        if (now > 1) {
            /* The lock said we were alone and we are not. Refuse, and say so: a writer that
             * carried on here is the fork. */
            atomic_fetch_sub(&s_in_flight, 1);
            if (s_write_lock) xSemaphoreGive(s_write_lock);
            HB_LOGE("evidence", "refused: %d writers in flight", now);
            return HB_ERR_BUSY;
        }
        int peak = atomic_load(&s_in_flight_peak);
        while (peak < now && !atomic_compare_exchange_weak(&s_in_flight_peak, &peak, now)) { }
    }

    /* Q369 closed: the state is loaded here, before anything is created, and an unreadable state refuses the record.
     * It used to be loaded in the middle of the write - after the artifact and its metadata were already on the
     * card - and chain_load() leaves the chain at count 0 with a zero head when the file does not parse. The
     * append then succeeded over that empty chain, chain_save() replaced the unreadable file, and the write
     * returned HB_OK: one record on the card, the case's whole chain gone, and nothing in the result to say so.
     * Refusing here leaves the state file byte-identical, so a card a person can repair keeps everything it had.
     *
     * Why not rebuild the state from the artifacts and the index instead of refusing: the chain is what proves
     * the artifacts are the ones that were written, in that order. The index lives inside the case directory a
     * rollback removes, and a chain rebuilt from what is on the card now would agree with whatever is on the
     * card now - the exact property someone with card access wants - with no way afterwards to tell a rebuilt
     * chain from a forged one. A refusal is recoverable by a person holding the card; a rebuild is not
     * detectable. */
    chain_load();
    if (s_chain_unreadable) {
        char state_path[112];
        chain_path(state_path, sizeof state_path);
        HB_LOGE("evidence", "record refused: the chain state at %s opened and could not be read - nothing "
                "was written and the file is untouched", state_path);
        return evidence_done(HB_ERR_CHAIN_UNREADABLE);
    }

    /* Q126: the metadata length was checked after the artifact had been renamed into
     * place and verified, so an over-long source_app or scope id returned HB_ERR and left
     * a file on disk with no metadata, no chain entry and no index line - an orphan
     * nothing references. The same format is measured here with a placeholder digest of
     * the right width, before anything is created, so a record either happens completely
     * or not at all. */
    /* Q531 closed: the digest, the file name and the clock are read before the bound is measured, and the measurement and
     * the write both go through meta_format(), so the bound is the length of the record the card will receive. */
    char dir[64], path[128], sha[HB_EVIDENCE_SHA_CAP];
    uint8_t digest[32];
    /* Asked before the record is built, because the record says in its own bytes how it is vouched for. A device with
     * no eFuse HMAC key writes an unsealed record that says so; it is not a refusal any more, and no test key reaches
     * this path (the host build's test key is a host fixture and answers hb_seal_key_present() there). */
    const bool can_seal = hb_seal_key_present(HB_SEAL_KEY_ID);
    mbedtls_sha256((const unsigned char *)data, len, digest, 0);
    hex(digest, 32, sha, sizeof(sha));
    char fname[HB_EVIDENCE_NAME_CAP];
    {
        size_t sl = 0;
        while (filename[sl] && filename[sl] != '.' && sl < 16) sl++;
        /* This cut is written to the card, so a fragment here is a filename no other tool can read: the stem
         * keeps its head (the digest beside it is what makes the name unique) and loses only whole characters. */
        sl = hb_utf8_prefix(filename, sl);
        snprintf(fname, sizeof fname, "%.*s-%.16s.json", (int)sl, filename, sha);
    }
    const char *tsrc = hb_time_source_str();
    const long t = (long)hb_time_unix();
    const unsigned long long mono_ms = (unsigned long long)(esp_timer_get_time() / 1000);
    {
        const int need = meta_format(NULL, 0, fname, len, sha, source_app, t, tsrc, mono_ms, can_seal);
        if (need <= 0 || (size_t)need >= HB_CHAIN_RECORD_MAX) {
            HB_LOGE("evidence", "record refused before any write: metadata would need %d bytes",
                    need);
            return evidence_done(HB_ERR);
        }
    }

    /* Q487 closed: the record is built into its buffer, and bounded, before anything is created. The bound used to be
     * looked at a second time after the artifact had been renamed into place, so a record whose metadata did not
     * fit left an artifact with no metadata, no chain entry and no index line - an orphan nothing references, and
     * exactly the shape Q126 was closed at the pre-flight. Two measurements of one record can disagree (Q370 closed); one
     * build cannot disagree with itself, so the bytes that are bounded here are the bytes that get written. */
    char meta[HB_CHAIN_RECORD_MAX];
    const int mlen = meta_format(meta, sizeof meta, fname, len, sha, source_app, t, tsrc, mono_ms, can_seal);
    if (mlen <= 0 || (size_t)mlen >= sizeof meta) {
        HB_LOGE("evidence", "record refused before any write: the metadata could not be built");
        return evidence_done(HB_ERR);
    }


    /* Q125: the space the record needs is reserved before the first write, instead of
     * opening on "mounted, not full". Artifact + metadata + index line + chain state, plus
     * a margin so the next record is not starting on the last cluster.
     *
     * N3: this guard was the A8 condition itself - `usage == HB_OK && total > used` - so a volume the HAL could not
     * measure skipped the reserve in the one writer that must not fail, and hb_store.h described this caller's answer
     * while this file did not call it. The decision is hb_store_room's now, and this is the caller that proceeds on
     * UNMEASURED on purpose: the record of what the device did matters more than the reserve, and refusing it would
     * lose the record instead of protecting it. A card that is full, or inside the reserve, is still refused, and
     * says which of the two it is. */
    {
        uint32_t used_kb = 0, total_kb = 0, free_kb = 0;
        const hb_result_t ur = hb_hal_storage_usage(&used_kb, &total_kb);
        const uint32_t need_kb = (uint32_t)((len + 2047u) / 1024u) + 4u + HB_EVIDENCE_RESERVE_KB;
        const hb_room_t room = hb_store_room(ur, used_kb, total_kb, need_kb, &free_kb);
        if (room == HB_ROOM_SHORT) {
            HB_LOGE("evidence", "record refused: needs %u KB, %u KB free - the evidence "
                    "chain is the one writer that asks", (unsigned)need_kb, (unsigned)free_kb);
            return evidence_done(HB_ERR);
        }
        if (room == HB_ROOM_FULL) {
            HB_LOGE("evidence", "record refused: the card is full (%u KB used of %u KB)",
                    (unsigned)used_kb, (unsigned)total_kb);
            return evidence_done(HB_ERR);
        }
        /* HB_ROOM_UNMEASURED falls through: the record is written, and the write itself reports whether it landed. */
    }

    /* Q142: the artifact's name is a fact about its bytes, not a claim about the order it was written in - the
     * name is <stem>-<first 16 hex of the digest>.json, built above with the digest it names. */
    /* Q184: identical bytes produce the same name, which is right for a store and wrong for
     * a log - the second write overwrote the artifact and its metadata while the chain
     * appended a second record, and verify then read record 2's metadata for record 1 and
     * reported CHAIN_BROKEN. The trigger is one button pressed twice (app_mission's note is a
     * constant string). An artifact identical to an existing one is not a new artifact, it is
     * a reference to the same bytes: the record already exists, so this returns the existing
     * one instead of appending a record that cannot be resolved. */
    {
        char mdir0[64], mpath0[128], apath0[128];
        snprintf(mdir0, sizeof(mdir0), "%s/cases/%s/metadata", hb_hal_storage_root(), s_case);
        snprintf(mpath0, sizeof(mpath0), "%s/%s.json", mdir0, fname);
        FILE *ex = fopen(mpath0, "rb");
        if (ex) {
            fclose(ex);
            /* Q199 face 1: the duplicate test was the metadata file alone. Metadata is written
             * before the chain append and the index line, and the artifact can be deleted or
             * lose its directory entry to a power cut, so metadata with no artifact behind it
             * made this return ALREADY_RECORDED - and hb_app.c reads that code as permission.
             * The record is the artifact, so the artifact is what gets checked. */
            /* The metadata at this path is content-addressed by the same digest, so the name it
             * carries must be this write's name. A metadata file naming some other artifact
             * inside captures/ is a path nothing needs, and following it would make this
             * branch write where the metadata points. */
            char named0[48];
            if (!artifact_path_from_meta(mpath0, apath0, sizeof apath0, named0, sizeof named0) ||
                strcmp(named0, fname) != 0) {
                HB_LOGE("evidence", "%s: metadata present but it does not name an artifact - refused",
                        fname);
                return evidence_done(HB_ERR_UNRECORDED);
            }
            FILE *art = fopen(apath0, "rb");
            if (art) {
                fclose(art);
                /* Q191: the digest is copied out before this return, so a caller that needs the
                 * hash gets it either way, and the result is its own code - a caller that reads
                 * HB_OK as permission must not be told "written" when nothing was written. */
                if (out_sha && sha_len) snprintf(out_sha, sha_len, "%s", sha);
                HB_LOGI("evidence", "%s already recorded (identical bytes) - not a second record", fname);
                return evidence_done(HB_ERR_ALREADY_RECORDED);
            }
            /* The record exists and its artifact does not. The bytes in hand are the bytes the
             * record names, so they go back: appending a second record for a record that
             * already exists is the Q184 defect, and the chain would then name one artifact
             * twice. A restore that fails leaves the record broken and says so. */
            const hb_result_t rr = write_artifact_atomic(apath0, data, len);
            if (rr != HB_OK) {
                HB_LOGE("evidence", "%s: the record exists but its artifact is missing and could "
                        "not be put back - the record stays broken", fname);
                return evidence_done(rr);
            }
            if (out_sha && sha_len) snprintf(out_sha, sha_len, "%s", sha);
            HB_LOGW("evidence", "%s: the record exists and its artifact was missing - put back, "
                    "not re-recorded", fname);
            return evidence_done(HB_ERR_ALREADY_RECORDED);
        }
    }
    snprintf(dir, sizeof(dir), "%s/cases/%s/captures", hb_hal_storage_root(), s_case);
    mkdir(dir, 0777);
    snprintf(path, sizeof(path), "%s/%s", dir, fname);

    /* Temp, flush, rename, read back, in one place: the duplicate path above has to put a
     * missing artifact back with exactly the same guarantees as the first write, and two
     * copies of this sequence is how the Q122 sync landed on a dead function. */
    const hb_result_t ar = write_artifact_atomic(path, data, len);
    if (ar != HB_OK) return evidence_done(ar);

    char mdir[64], mpath[112];
    snprintf(mdir, sizeof(mdir), "%s/cases/%s/metadata", hb_hal_storage_root(), s_case);
    mkdir(mdir, 0777);
    snprintf(mpath, sizeof(mpath), "%s/%s.json", mdir, fname);
    /* Q545 closed: the metadata goes through the same function as the artifact. It used to be an inline fopen(mpath,
     * "wb") with fwrite, fflush, fsync, fclose - no temp name, no rename, no directory sync, no read-back - while
     * the chain then appended the buffer rather than the bytes on disk. A power cut mid-write left a truncated
     * record at the metadata's final path and a chain that had hashed the whole buffer, which is the one thing an
     * evidence trail exists not to do; and two copies of a write sequence is how the Q122 sync landed on a dead
     * function. One path now, and it refuses before the chain append rather than after it. */
    /* D137: the record goes on the card sealed, and the chain hashes the bytes that are on the card - not the
     * plaintext, or the verifier would hash something no file holds. A record that cannot be sealed is not written
     * at all: a plaintext record is a record nothing vouches for, and the failure says which refusal it was. */
    uint8_t sealed[HB_CHAIN_RECORD_MAX + HB_RECORD_HEADER_LEN + 48 + 12 + 16];
    const size_t slen = hb_record_size((size_t)mlen);
    if (slen > sizeof sealed) {
        HB_LOGE("evidence", "record refused: %u bytes is too long to seal", (unsigned)mlen);
        return evidence_done(HB_ERR_UNRECORDED);
    }
    /* Q652 part 3: a device with no key writes the record's own bytes, which say "seal":"none" and why. A seal that
     * fails for any other reason is still a refusal - the line between a stated limit and a defect. */
    const uint8_t *rec = (const uint8_t *)meta;
    size_t rec_len = (size_t)mlen;
    if (can_seal) {
        const hb_record_result_t sr = hb_record_seal(HB_SEAL_KEY_ID, (const uint8_t *)meta, (size_t)mlen,
                                                     sealed, sizeof sealed);
        if (sr != HB_RECORD_OK) {
            HB_LOGE("evidence", "record refused: %s (%s)", hb_record_result_name(sr), hb_record_seal_reason());
            return evidence_done(HB_ERR_UNRECORDED);
        }
        rec = sealed;
        rec_len = slen;
    }
    const hb_result_t mr = write_artifact_atomic(mpath, rec, rec_len);
    if (mr != HB_OK) { HB_LOGE("evidence", "metadata write failed %s", mpath); return evidence_done(mr); }

    // Chain before the index claims the record exists: an artifact that is listed
    // but not chained is the gap this closes. The state itself was loaded at the top of this
    // function (Q369 closed), before the artifact was created; this is only where the record joins it.
    /* Q209 closed: the count is a precondition of the write, not a consequence of it. Raised after the
     * append it could fail with its result swallowed, leaving a record the count does not cover -
     * and because the comparison is n < hw, a count that is too low never fires, so every later
     * rollback down to it passes. Raised here, a failed raise refuses the write before the chain
     * records anything; the append failing puts the count back. */
    /* The chain the record is about to join has to be the chain the card holds. This is the write path's own
     * check, the one the console command used to be the only way to ask for. */
    if (!chain_agrees_with_card(s_chain.count, s_chain.head)) {
        /* The write that noticed stops the case, not only itself: a full card and an edited chain state both produce
         * HB_ERR_UNRECORDED on this path and mean opposite things about the evidence, so the state is entered from
         * this branch and nowhere else. */
        case_enter_readonly("the chain on the card is not the chain this device holds");
        return evidence_done(HB_ERR_UNRECORDED);
    }
    {
        const hb_result_t hr = case_hw_raise(s_chain.count + 1);
        if (hr != HB_OK) {
            HB_LOGE("evidence", "record refused: the count this device keeps outside the card "
                    "could not be raised (%d)", (int)hr);
            return evidence_done(hr);
        }
    }
    hb_result_t cr = hb_chain_append(&s_chain, rec, rec_len);
    if (cr != HB_OK) {
        (void)case_hw_set(s_chain.count);   /* the append did not happen, so neither did the count */
        HB_LOGE("evidence", "chain append failed (%d)", (int)cr);
        return evidence_done(cr);
    }
    if (chain_save() != HB_OK) { HB_LOGE("evidence", "chain state not saved"); return evidence_done(HB_ERR); }

    /* The index line is the last write, and D8 says a record is only complete
     * once it is listed. Three results used to be ignored here - fopen, the
     * write, the flush - and the function returned HB_OK anyway, so a full card
     * left a chain record the index never named and the verifier called it a
     * broken chain on a case whose artifacts were all intact (Q11). The chain
     * and the metadata stay: they are consistent with the artifact, and the
     * verifier now reports the missing line as an index that is short. */
    char ipath[96];
    snprintf(ipath, sizeof(ipath), "%s/cases/%s/index.jsonl", hb_hal_storage_root(), s_case);
    /* Q207: the index line is the same facts as the metadata record, minus the fields the
     * record adds, so it cannot be longer than HB_CHAIN_RECORD_MAX - and it used to be a bare
     * 320. It needed 207 of those on the day it was written (192 of format plus rules-1 and
     * parser-1), so 112 characters of version-string growth would have taken the
     * `llen < sizeof line` branch below and returned HB_ERR after the chain record and the
     * metadata had already landed: a chain record the index never names, which verify reports
     * as a short index on a case whose artifacts are all intact. Same shape as Q206 closed, found the
     * same way, and the fix is the same constant rather than a second number to keep in step.
     * No test can demonstrate the difference today - it needs 112 characters of version growth
     * to reach the old cap - so this is a defensive bound, not a defect with an observed
     * failure, and it is recorded as such. */
    char line[HB_EVIDENCE_INDEX_CAP];
    const int llen = snprintf(line, sizeof line,
                "{\"file\":\"%s\",\"sha256\":\"%s\",\"n\":%u,\"ms\":%lu,\"rules\":\"%s\",\"parser\":\"%s\"}\n",
                fname, sha, (unsigned)s_chain.count,
                (unsigned long)(esp_timer_get_time() / 1000),
                HB_RULES_VERSION, HB_PARSER_VERSION);
    bool index_ok = false;
    if (llen > 0 && (size_t)llen < sizeof line) {
        FILE *i = fopen(ipath, "a");
        if (i) {
            const bool wrote = fwrite(line, 1, (size_t)llen, i) == (size_t)llen;
            const bool flushed = fflush(i) == 0 && fsync(fileno(i)) == 0;
            const bool closed = fclose(i) == 0;
            index_ok = wrote && flushed && closed;
        }
    }
    if (!index_ok) {
        HB_LOGE("evidence", "index line for %s did not land; the chain has the record", fname);
        return evidence_done(HB_ERR);
    }
    s_count++;
    if (out_sha && sha_len) snprintf(out_sha, sha_len, "%s", sha);
    HB_LOGI("evidence", "%s saved (%u bytes)", fname, (unsigned)len);
    return evidence_done(HB_OK);
}

/* The checkpoint writer. The station signs and this device validates and writes: the blob is an input and is not
 * modified, and a blob this build cannot read is a blob it does not write. It refuses when the chain does not agree
 * with the card, for the same reason the record writer does - a checkpoint over a head this device is not holding
 * would attest to something else - and it writes through a temporary name and renames, so a power cut never leaves a
 * half checkpoint at the final name. It does not promise durability: FAT on this card gives no directory fsync, so
 * the rename can be lost after the bytes land (queue row 41), and the reader's verdicts are what make that visible. */
hb_result_t hb_evidence_checkpoint_write(const uint8_t *blob, size_t len, char *why, size_t wn)
{
    if (why && wn) why[0] = '\0';

    hb_ckpt_t ck;
    char cwhy[192];
    if (hb_ckpt_parse(blob, len, &ck, cwhy, sizeof cwhy) != HB_CKPT_OK) {
        if (why) snprintf(why, wn, "%s", cwhy);
        return HB_ERR_STATE;
    }
    if (!s_case[0]) {
        if (why) snprintf(why, wn, "no case is open, so there is no head to checkpoint");
        return HB_ERR_NOCASE;
    }
    chain_load();   /* this case's chain, not the previous case's: the same rule the other readers follow */
    if (!chain_agrees_with_card(s_chain.count, s_chain.head)) {
        if (why) snprintf(why, wn, "the chain on the card is not the chain this device holds, so a checkpoint "
                          "now would attest to a head this device cannot see");
        return HB_ERR_UNRECORDED;
    }

    /* Q523 closed: the blob names the head it was signed over. A station that signed some other chain, or this one before
     * the last record, produces a blob that parses and attests to something this case does not hold. */
    if (!ck.head || memcmp(ck.head, s_chain.head, HB_CHAIN_HASH_LEN) != 0) {
        if (why) snprintf(why, wn, "the checkpoint is over a different head than the one this device holds for "
                          "case %s (%u records), so it was not filed", s_case, (unsigned)s_chain.count);
        return HB_ERR_UNRECORDED;
    }

    char tmp[192], fin[176];
    snprintf(tmp, sizeof tmp, "%s/cases/%s/chain.sig.tmp", hb_hal_storage_root(), s_case);
    snprintf(fin, sizeof fin, "%s/cases/%s/chain.sig", hb_hal_storage_root(), s_case);

    FILE *f = fopen(tmp, "wb");
    if (!f) {
        if (why) snprintf(why, wn, "the checkpoint could not be created for writing");
        return HB_ERR;
    }
    const bool wrote = fwrite(blob, 1, len, f) == len;
    const bool flushed = fflush(f) == 0 && fsync(fileno(f)) == 0;
    const bool closed = fclose(f) == 0;
    if (!(wrote && flushed && closed)) {
        (void)remove(tmp);
        if (why) snprintf(why, wn, "the checkpoint did not reach the card");
        return HB_ERR;
    }
    if (rename(tmp, fin) != 0) {
        (void)remove(tmp);
        if (why) snprintf(why, wn, "the checkpoint was written and could not be put in place");
        return HB_ERR;
    }
    HB_LOGI("evidence", "checkpoint written (%u bytes, key %u)", (unsigned)len, (unsigned)ck.key_id);
    return HB_OK;
}

size_t hb_evidence_count(void)
{
    /* Q379 closed: this was a RAM counter, zeroed at boot and at every case change, so a device that had just restarted told
     * the operator "0 artifacts" for a case whose chain says N - the screen contradicting the card. The chain state is
     * the count of records this case holds, and it is on the card: the counter is what the writer raises in flight, and
     * the chain is what answers once a case is open. */
    if (s_case[0]) {
        chain_load();
        return (size_t)s_chain.count;
    }
    return s_count;
}

/* Q331: what the writer's own guard saw. Read by host/tests/test_evidence_lock.c; the peak is
 * the assertion that no two writers were ever inside at once. */
int hb_evidence_in_flight(void) { return atomic_load(&s_in_flight); }
int hb_evidence_in_flight_peak(void) { return atomic_load(&s_in_flight_peak); }

void hb_evidence_chain_head(uint8_t out[HB_CHAIN_HASH_LEN], uint32_t *count)
{
    chain_load();
    if (out) memcpy(out, s_chain.head, HB_CHAIN_HASH_LEN);
    if (count) *count = s_chain.count;
}

// Recompute the chain from what is on the card, one record at a time, and compare
// it with the head that was saved. Every refusal names what it found, because a
// verifier that only says "bad" is a verifier nobody can act on.
/* Does the index name this file? Read the index again for each artifact rather than keeping
 * every name in RAM: a case holds tens of records, and 96 bytes times a few hundred is not
 * worth reserving on a device where the volume is the constraint. */
#ifdef HB_HOST_BUILD
/* Test-only, compiled out of firmware: a case counts these rather than timing the verify, because a millisecond number
 * reads as proof and is not one. */
unsigned hb_evidence_index_opens_test;
#endif

static bool index_names_file(const char *ipath, const char *name)
{
    FILE *f = fopen(ipath, "rb");
#ifdef HB_HOST_BUILD
    if (f) hb_evidence_index_opens_test++;
#endif
    if (!f) return false;
    char line[512], want[128];
    snprintf(want, sizeof want, "\"file\":\"%.96s\"", name);
    bool found = false;
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, want)) { found = true; break; }
    }
    fclose(f);
    return found;
}

bool hb_evidence_sealing(void)
{
    return hb_seal_key_present(HB_SEAL_KEY_ID);
}

hb_result_t hb_evidence_verify(char *why, size_t wn)
{
    if (why && wn) why[0] = 0;
    if (!hb_hal_storage_mounted()) {
        if (why) snprintf(why, wn, "storage is not mounted");
        return HB_ERR_NO_HW;
    }
    chain_load();
    if (s_chain_unreadable) {
        /* Q225 closed: the new state exists and cannot be read. That is not "nothing recorded" and not a
         * broken chain: a good copy may still be on the card, and the verdict has to say which file
         * the device could not read so the operator can look at it. */
        /* Q394 closed: the sentence promised that copy whether or not it existed, and on a card whose chain
         * state was corrupted there was no copy at all - a successful load removes it - so the screen
         * told the operator a good copy was on the card while the chain was gone. The copy is looked
         * for before it is named; when it is absent the verdict says the chain is gone and what to do
         * about it instead of naming a file that is not there. */
        char lp[112];
        chain_path_legacy(lp, sizeof lp);
        FILE *lf = fopen(lp, "rb");
        const bool legacy_present = (lf != NULL);
        if (lf) fclose(lf);
        if (why && legacy_present) {
            snprintf(why, wn, "the chain state at %s/chain/%s.json opened and could not be read; "
                      "the copy in the case directory is still on the card",
                      hb_hal_storage_root(), s_case);
        } else if (why) {
            snprintf(why, wn, "the chain state at %s/chain/%s.json opened and could not be read, and "
                      "no other copy of it is on this card: the chain is gone. "
                      "Do not write to the card; copy the records off it before anything else",
                      hb_hal_storage_root(), s_case);
        }
        return HB_ERR_CHAIN_UNREADABLE;
    }
    if (s_chain_legacy_only) {
        /* Q209 closed: the state is in the old location, inside the directory a rollback removes, and it
         * could not be moved. That is not a silent fallback and not a broken chain: it is a chain
         * whose count lives somewhere a rollback can reach. */
        if (why) snprintf(why, wn, "the chain state is in the old location inside the case "
                          "directory, where a rollback can remove it, and it could not be moved");
        return HB_ERR_CHAIN_LEGACY;
    }
    uint8_t head[HB_CHAIN_HASH_LEN];
    memset(head, 0, sizeof head);

    char ipath[112];
    snprintf(ipath, sizeof(ipath), "%s/cases/%s/index.jsonl", hb_hal_storage_root(), s_case);
    FILE *f = fopen(ipath, "rb");
#ifdef HB_HOST_BUILD
    if (f) hb_evidence_index_opens_test++;
#endif
    if (!f) {
        /* Q207: this branch used to return HB_OK when the chain count was 0, which is what a
         * deleted case directory looks like from here - so a rolled-back engagement reported the
         * strongest verdict in the product, on a fresh boot, with an empty explanation. The count
         * is now consulted before the early return, and "nothing recorded" is its own verdict
         * rather than a pass. */
        const unsigned long hw = case_hw_get();
        if (s_chain.count == 0) {
            if (hw > 0) {
                if (why) snprintf(why, wn, "no chain state on the card, but this device recorded "
                                  "%lu record(s) for this case before", hw);
                return HB_ERR_CHAIN_ROLLBACK;
            }
            if (why) snprintf(why, wn, "nothing is recorded for case %s", s_case);
            return HB_ERR_NO_RECORDS;
        }
        if (why) snprintf(why, wn, "the chain covers %u records but the index is missing",
                          (unsigned)s_chain.count);
        return HB_ERR_CHAIN_BROKEN;
    }

    uint32_t n = 0;
    uint32_t unsealed = 0;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char file[96] = {0}, sha[80] = {0};
        if (sscanf(line, "{\"file\":\"%95[^\"]\",\"sha256\":\"%79[^\"]\"", file, sha) != 2) {
            if (why) snprintf(why, wn, "index line %u is not readable", (unsigned)(n + 1));
            fclose(f);
            return HB_ERR_CHAIN_BROKEN;
        }
        n++;

        char cap[176];
        snprintf(cap, sizeof(cap), "%s/cases/%s/captures/%s", hb_hal_storage_root(), s_case, file);
        char got[65];
        const hb_result_t hr = hash_file(cap, got, sizeof got);
        if (hr == HB_ERR_NO_HW) {
            if (why) snprintf(why, wn, "record %u: %s is missing", (unsigned)n, file);
            fclose(f);
            return HB_ERR_CHAIN_BROKEN;
        }
        if (hr == HB_ERR_CARD_READ) {
            /* Q376 closed: the file is there and could not be read. Saying so is the difference between a card that failed
             * and a card that lied, and only one of those is a tamper claim. */
            if (why) snprintf(why, wn, "record %u: %s could not be read from the card - a read failure, not a "
                              "hash mismatch", (unsigned)n, file);
            fclose(f);
            return HB_ERR_CARD_READ;
        }
        if (hr != HB_OK) {
            if (why) snprintf(why, wn, "record %u: %s could not be hashed (%s)", (unsigned)n, file,
                              hb_result_name(hr));
            fclose(f);
            return hr;
        }
        if (strcmp(got, sha) != 0) {
            if (why) snprintf(why, wn, "record %u: %s does not hash to its record", (unsigned)n, file);
            fclose(f);
            return HB_ERR_IMAGE_HASH;
        }

        char mpath[176];
        snprintf(mpath, sizeof(mpath), "%s/cases/%s/metadata/%s.json", hb_hal_storage_root(), s_case, file);
        /* Q211: the reader and the writer share HB_CHAIN_RECORD_MAX, so "writer caps at 511, reader
         * reads 511" is true by construction rather than by two 512s that happen to agree. A record
         * on the card cannot be longer than that: the writer refuses an over-long record before it
         * writes anything (Q126). The metadata's own length has no compile-time maximum, because it
         * carries the app name and the scope id, which are caller-supplied pointers; the runtime
         * refusal before the first write is what bounds it. */
        char meta[HB_CHAIN_RECORD_MAX];
        FILE *mf = fopen(mpath, "rb");
        if (!mf) {
            if (why) snprintf(why, wn, "record %u: metadata for %s is missing", (unsigned)n, file);
            fclose(f);
            return HB_ERR_CHAIN_BROKEN;
        }
        size_t mlen = fread(meta, 1, sizeof meta, mf);
        fclose(mf);
        if (mlen == 0 || mlen >= sizeof meta) {
            if (why) snprintf(why, wn, "record %u: metadata for %s is not readable", (unsigned)n, file);
            fclose(f);
            return HB_ERR_CHAIN_BROKEN;
        }

        /* D137: the reader decides from the bytes, and a plaintext record is refused by name. Without this the
         * chain verifies over bytes anything on the card could have written, which is the strongest verdict in the
         * product reported for a file a text editor made. */
        {
            uint8_t body[HB_CHAIN_RECORD_MAX];
            size_t blen = 0;
            uint32_t kid = 0;
            /* Q652 part 3: how the record is vouched for is in its own bytes, and the verdict says how many of them
             * nothing signed. A chain of unsealed records proves their order and content; it does not prove who wrote
             * them, and a reader who is not told that will read "head matches" as the stronger claim. */
            if (hb_record_kind((const uint8_t *)meta, mlen) == HB_RECORD_KIND_PLAINTEXT) unsealed++;
            const hb_record_result_t ar = hb_record_accept((const uint8_t *)meta, mlen, body, sizeof body - 1,
                                                           &blen, &kid);
            if (ar != HB_RECORD_OK) {
                if (why) snprintf(why, wn, "record %u: %s is refused - %s", (unsigned)n, file,
                                  hb_record_result_name(ar));
                fclose(f);
                return HB_ERR_CHAIN_BROKEN;
            }
            body[blen] = 0;
            /* The record's body names the artifact's digest and the index line names it too: two writers of one fact
             * and, until now, one reader. Verify trusted the index line for the digest and the record only for its
             * tag, so a record whose body named a different artifact verified clean - the file was checked against the
             * index, and the record that is supposed to describe that file was never asked. */
            {
                const char *p = strstr((const char *)body, "\"sha256\":\"");
                if (p == NULL) {
                    if (why) snprintf(why, wn, "record %u: %s names no artifact digest", (unsigned)n, file);
                    fclose(f);
                    return HB_ERR_CHAIN_BROKEN;
                }
                char msha[65];
                size_t i = 0;
                for (p += 10; *p && *p != '"' && i < sizeof msha - 1; p++) msha[i++] = *p;
                msha[i] = 0;
                if (strcmp(msha, got) != 0) {
                    if (why) snprintf(why, wn,
                                      "record %u: %s does not match the digest its own record names", (unsigned)n, file);
                    fclose(f);
                    return HB_ERR_IMAGE_HASH;
                }
            }
        }
        uint8_t next[HB_CHAIN_HASH_LEN];
        hb_result_t r = hb_chain_step(head, n, meta, mlen, next);
        if (r != HB_OK) {
            if (why) snprintf(why, wn, "record %u: chain step refused (%d)", (unsigned)n, (int)r);
            fclose(f);
            return r;
        }
        memcpy(head, next, sizeof head);
    }
    fclose(f);

    if (n != s_chain.count) {
        /* A lost index line is not a broken chain: the records it does hold all
         * verified, and the chain covers more than the index names. Saying which
         * is which is the difference between "your card lost a line" and "your
         * evidence was tampered with" (Q11). */
        if (why) {
            if (n < s_chain.count)
                snprintf(why, wn, "the index is short by %u record(s): it holds %u, the chain covers %u",
                         (unsigned)(s_chain.count - n), (unsigned)n, (unsigned)s_chain.count);
            else
                snprintf(why, wn, "the index holds %u records, the chain covers %u",
                         (unsigned)n, (unsigned)s_chain.count);
        }
        return HB_ERR_CHAIN_ORDER;
    }
    if (memcmp(head, s_chain.head, HB_CHAIN_HASH_LEN) != 0) {
        if (why) snprintf(why, wn, "the recomputed head does not match the saved head");
        return HB_ERR_CHAIN_BROKEN;
    }
    /* Q134: the count is the thing a rollback attacks, so it is compared against a count
     * kept outside this directory before anything else is believed. */
    {
        /* Q212 closed: this comparison is a card-only-rollback detector. Both of its operands live on
         * flash - the count in NVS, the chain on the card - so a restore that puts both back to a
         * point where they agreed moves them together and this check cannot see it. What is
         * detected, what is not, and the one thing on this board that would turn "the device cannot
         * tell" into "the recipient can" (a signed checkpoint from a provisioning station, Q183)
         * is docs/ROLLBACK.md. Do not read a clean verdict here as more than it is. */
        const unsigned long hw = case_hw_get();
        if (hw > 0 && n < hw) {
            if (why) snprintf(why, wn, "the chain is shorter than the last count this device "
                              "recorded: %u records now, %lu before", (unsigned)n, hw);
            return HB_ERR_CHAIN_ROLLBACK;
        }
        /* Q210 closed: a count of 0 with records on the card means the detector cannot run at all - NVS
         * was erased, or the card predates the count being raised at write time. Saying so is not
         * a rollback refusal (that would be a false alarm on every older card), and it is not a
         * skipped comparison either. The count is raised here so the next verify can detect one. */
        if (hw == 0 && n > 0) {
            (void)case_hw_raise(n);
            if (why) snprintf(why, wn, "this device has no record count for this case, so a "
                              "rollback cannot be detected; %u record(s) verified", (unsigned)n);
            return HB_ERR_CHAIN_NOCOUNT;
        }
        (void)case_hw_raise(n);
    }

    /* Q566: this scan is above the checkpoint ladder, not below it. Below, it was unreachable on every device
     * this build can produce: with no chain.sig the function returned CHAIN_UNSIGNED at the ladder's first rung
     * and never reached captures/; with a chain.sig it returned CHAIN_UNCHECKED, because this build carries no
     * station key; with no count it returned NOCOUNT. So a file copied onto the card by hand reported "no signed
     * head" instead of "something no record names", while the console still offered UNLISTED ARTIFACTS as a
     * verdict. An artifact no record names is a fact about the card that needs no signature to see. */
    /* Q127: this walked the index and never looked at captures/, so an artifact on the card
     * with no index line - a power cut between the two writes, Q126's orphan, a file copied
     * in by hand - reported as nothing at all. That is the failure in the wrong direction on
     * a device built to be evidence. */
    {
        char cdir[176];
        snprintf(cdir, sizeof cdir, "%s/cases/%s/captures", hb_hal_storage_root(), s_case);
        DIR *d = opendir(cdir);
        /* Q567: a directory that will not open used to fall through to the strongest verdict in the product -
         * "N records, head matches" - from a check that could not read its own input. A checker that cannot read
         * what it is checking does not get to say the card is clean. */
        if (!d) {
            if (why) snprintf(why, wn, "the captures directory could not be opened, so nothing can say whether the "
                              "card holds artifacts no record names (%s)", cdir);
            return HB_ERR_CARD_READ;
        }
        if (d) {
            struct dirent *ent;
            char first[96] = "";
            uint32_t unlisted = 0;
            uint32_t oncard = 0;
            /* The count first. The scan below opens index.jsonl once per file on the card, so a clean card with n
             * records cost n opens of the index - the ordinary case paying the error case's price. Every index line's
             * file was hashed above, so if the number of record files in captures/ equals the number of index lines
             * there is no file there that no record names, and the scan is not run. It runs only when the two
             * disagree, and then it opens the index per file to say which file it is.
             * The one shape this cannot see: a hand-written duplicate index line together with a hand-placed
             * artifact, which keeps the counts equal. Whoever writes that can rewrite every file in the case
             * consistently, which is the limit this whole check already states - consistency, not authenticity. */
            while ((ent = readdir(d)) != NULL) {
                if (ent->d_name[0] == '.') continue;
                if (!hb_store_name_ok(ent->d_name)) continue;
                oncard++;
            }
            if (oncard != n) {
                rewinddir(d);
                while ((ent = readdir(d)) != NULL) {
                    if (ent->d_name[0] == '.') continue;
                    if (!hb_store_name_ok(ent->d_name)) continue;   // a temp or junk, not a record
                    if (index_names_file(ipath, ent->d_name)) continue;
                    unlisted++;
                    if (!first[0]) snprintf(first, sizeof first, "%.95s", ent->d_name);
                }
            }
            closedir(d);
            if (unlisted) {
                if (why) snprintf(why, wn, "%u artifact(s) on the card that no record names, first %s",
                                  (unsigned)unlisted, first);
                return HB_ERR_CHAIN_UNLISTED;
            }
        }
    }
    /* Q132: everything above proves four files in one directory agree with each other.
     * Anyone with write access to that directory can rewrite all four consistently, so the
     * check is consistency, not authenticity. The signature check that turns one into the
     * other already existed and had no caller - hb_evidence_verify_head_sig - so it is
     * called here when a checkpoint is present, and its absence is its own verdict rather
     * than a quiet "ok". The device must not sign its own head: a provisioning station's
     * signature is the thing worth having, and this build carries no such key (Q96). */
    {
        char sp[176];
        snprintf(sp, sizeof sp, "%s/cases/%s/chain.sig", hb_hal_storage_root(), s_case);
        FILE *sf = fopen(sp, "rb");
        bool sig_present = (sf != NULL);
        if (sf) {
            /* One byte more than the largest legal checkpoint, so a file with more after it is a read the parser
             * refuses as too long rather than one silently cut to fit. */
            uint8_t blob[HB_CKPT_ALG1_TOTAL + 1];
            const size_t got = fread(blob, 1, sizeof blob, sf);
            fclose(sf);
            {
                /* Two shapes, and the file says which it is: a leading magic is a version 1 checkpoint, anything
                 * else is the shape written before this format. The parser owns that decision and every sentence
                 * for a file it cannot use, so this block does not repeat them. */
                hb_ckpt_t ck;
                char cwhy[192];
                const hb_ckpt_verdict_t cv = hb_ckpt_parse(blob, got, &ck, cwhy, sizeof cwhy);
                if (cv != HB_CKPT_OK && cv != HB_CKPT_OLD_SHAPE) {
                    /* Q371 closed's rule, one shape further on: present and unusable is not absent, and the sentence
                     * says what it read rather than which branch it took. */
                    if (why) snprintf(why, wn, "%u records agree with each other; a checkpoint is on this card "
                                      "and cannot be read: %s", (unsigned)n, cwhy);
                    return HB_ERR_CHAIN_UNREADABLE;
                }
                const uint32_t key_id = (cv == HB_CKPT_OK) ? ck.key_id
                                        : (uint32_t)blob[0] | ((uint32_t)blob[1] << 8) |
                                          ((uint32_t)blob[2] << 16) | ((uint32_t)blob[3] << 24);
                const uint8_t *const csig = (cv == HB_CKPT_OK) ? ck.sig : blob + HB_CKPT_KEY_ID_LEN;
                const size_t csig_n = (cv == HB_CKPT_OK) ? (size_t)ck.sig_len : got - HB_CKPT_KEY_ID_LEN;
                /* Q214 closed: this returned CHAIN_BROKEN for two different things - a device with no key,
                 * and a checkpoint that is present and forged. The day a station writes a
                 * checkpoint, every unprovisioned device would have told its operator the chain was
                 * broken, on records that agree with each other and are fine. Three verdicts now:
                 * no checkpoint is UNCHECKED-adjacent (UNSIGNED below), a checkpoint this device
                 * cannot check is CHAIN_UNCHECKED, and a signature that is wrong is CHAIN_BROKEN -
                 * the only one of the three that is a finding about the evidence. */
                const hb_result_t vr = hb_evidence_verify_head_sig(csig, csig_n, key_id);
                if (vr == HB_ERR_MANIFEST_KEY) {
                    if (why) snprintf(why, wn, "%u records agree with each other; a signed head is on "
                                      "the card under key %u and this device holds no key to check "
                                      "it, so it is unverified here and checkable by whoever holds "
                                      "that key", (unsigned)n, (unsigned)key_id);
                    return HB_ERR_CHAIN_UNCHECKED;
                }
                if (vr != HB_OK) {
                    if (why) snprintf(why, wn, "the saved head does not verify against key %u",
                                      (unsigned)key_id);
                    return HB_ERR_CHAIN_BROKEN;
                }
                /* D24: signed_ok was set here and never read, so this sentence was written and then overwritten by
                 * the weaker "head matches" line at the end of the function - a caller could not tell a head that
                 * verified against a station's key from one nobody checked. The verdict is returned where the
                 * evidence for it is. */
                if (why) snprintf(why, wn, unsealed ? "%u records, head matches, signed by key %u; %u of them NOT SEALED (no provisioning yet)"
                                  : "%u records, head matches, signed by key %u",
                                  (unsigned)n, (unsigned)key_id, (unsigned)unsealed);
                return HB_OK;
            }
        }
        if (!sig_present && access(sp, F_OK) != 0) {
            /* The absence claim is proved at the moment it is made: no file was open at the top of this block
             * and there is none at this path now. A checkpoint that is present and cannot be verified has
             * already returned above, so reaching here with a checkpoint on the card would be one this code
             * saw and did not judge. Q371 closed's rule, enforced by check_absence_proof. */
            if (why) snprintf(why, wn, "%u records agree with each other; no signed head "
                              "checkpoint on this card, so nothing says this device wrote them",
                              (unsigned)n);
            return HB_ERR_CHAIN_UNSIGNED;
        }
    }

    if (why) snprintf(why, wn, unsealed ? "%u records, head matches; %u of them NOT SEALED (no provisioning yet)"
                      : "%u records, head matches", (unsigned)n, (unsigned)unsealed);
    return HB_OK;
}

// The saved head, signed. On a device the signature comes from the provisioning
// station (RSA-PSS over SHA-256(head), the only scheme Secure Boot v2 signs);
// this is the on-demand half of the check, and it verifies nothing about the
// records themselves, which hb_evidence_verify() does.
hb_result_t hb_evidence_verify_head_sig(const uint8_t *sig, size_t siglen, uint32_t key_id)
{
    chain_load();
    return hb_evidence_head_verify(s_chain.head, sig, siglen, key_id);
}
