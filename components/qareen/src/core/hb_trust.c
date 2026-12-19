/* C01: the trust-on-first-use state table. See hb_trust.h.
 *
 * The order of the checks is the design: a card that cannot be read is decided before anything
 * the store says, because the chain is the authority and an unreadable chain means this device
 * cannot know whether it was ever provisioned. A store that will not parse is decided before the
 * chain is consulted at all, because a store that lies about its own contents must never be read
 * as "empty" and handed the first-use path. */
#include "hb_trust.h"

/* 11j: called once, from hb_trust_init() below. The decision is the store's own business; what a
 * caller outside this file wants is the state it arrived at, not the rule that got there. The
 * truth table is driven through hb_trust_init() and hb_trust_state(). */
static hb_trust_state_t trust_decide(const hb_trust_facts_t *f)
{
    if (!f) return HB_TRUST_CORRUPT;
    if (!f->card_readable) return HB_TRUST_NO_CARD;
    if (!f->store_parsed) return HB_TRUST_CORRUPT;
    if (f->store_has_key) {
        /* A key the chain does not record is a key nobody can account for. */
        return f->chain_has_this ? HB_TRUST_TRUSTED : HB_TRUST_CORRUPT;
    }
    /* No key in the store. Whether that is first use or loss is the chain's answer, not ours. */
    return f->chain_has_any ? HB_TRUST_LOST : HB_TRUST_UNPROVISIONED;
}

const char *hb_trust_state_name(hb_trust_state_t s)
{
    switch (s) {
    case HB_TRUST_UNPROVISIONED: return "never provisioned";
    case HB_TRUST_TRUSTED:       return "trusted";
    case HB_TRUST_LOST:          return "key lost";
    case HB_TRUST_CORRUPT:       return "store corrupt";
    case HB_TRUST_NO_CARD:       return "no card";
    default:                     return "unknown";
    }
}

const char *hb_trust_refusal(hb_trust_state_t s)
{
    switch (s) {
    case HB_TRUST_UNPROVISIONED:
        return NULL;   /* allowed, with a confirmation */
    case HB_TRUST_TRUSTED:
        return NULL;   /* allowed when the key matches; a mismatch has its own sentence */
    case HB_TRUST_NO_CARD:
        /* "the case card" was a term the operator has not met: the rest of the product says "the
         * card" - "Check the card, then start it again". A refusal that sends someone looking for a
         * thing they cannot name is a refusal they will ignore. */
        return "refused: the device needs the card its evidence is written to - insert that card "
               "and try again";
    case HB_TRUST_LOST:
        return "refused: the chain records a trusted key this device no longer has. That is loss, "
               "not a new device. Replace the trusted key from Settings or the console.";
    case HB_TRUST_CORRUPT:
        return "refused: the trust store does not match the chain record for it. Replace the "
               "trusted key from Settings or the console; this device will not learn a new key "
               "by itself.";
    default:
        return "refused: the trust store is in a state this build does not understand.";
    }
}

const char *hb_trust_first_use_sentence(void)
{
    /* 86 characters: two lines at the smallest face on a 320 px page. "Trusted from now on" is the
     * claim this page can support once the operator confirms, and it is why this string may not be
     * used as a refusal - a refusal that said it would be the page claiming a trust that did not
     * happen. The unconfirmed path below has its own sentence for exactly that reason. */
    return "Never verified a token. Trusted from now on. Compare it with what your signer prints.";
}

/* ---------------------------------------------------------------- the store and the chain */

#include "hb_config.h"
#include "hb_crypto.h"
#include "hb_evidence.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "hb_time.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static hb_trust_state_t s_state = HB_TRUST_UNPROVISIONED;
static char s_pem[900];
static char s_fp[HB_TRUST_FP_HEX + 1];
static uint32_t s_key_id;
static char s_refusal[384];

static void hex(const uint8_t *b, size_t n, char *out)
{
    static const char *D = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) { out[i * 2] = D[b[i] >> 4]; out[i * 2 + 1] = D[b[i] & 15]; }
    out[n * 2] = 0;
}

hb_result_t hb_trust_fingerprint_of(const char *pem, char out[HB_TRUST_FP_HEX + 1])
{
    if (!pem || !pem[0] || !out) return HB_ERR_ARG;
    uint8_t h[HB_SHA256_LEN];
    if (hb_sha256(pem, strlen(pem), h) != HB_OK) return HB_ERR;
    hex(h, sizeof h, out);
    return HB_OK;
}

static bool fp_of(const char *pem, char *out)
{
    return hb_trust_fingerprint_of(pem, out) == HB_OK;
}

/* The chain is the authority, so this reads the card. False means the card could not be read at
 * all, which the table treats as NO_CARD rather than as an empty chain. */
static bool chain_scan(const char *want_fp, bool *any, bool *this_one)
{
    *any = false;
    *this_one = false;
    char caseid[64] = "";
    hb_config_get_str("case", caseid, sizeof caseid, "");
    if (!caseid[0]) {
        /* A device nobody has begun a case on has recorded nothing yet, which is not the same fact as a card that
         * cannot be read - and reading it as the second one refused first use on a brand new device with "insert
         * that card" while the card was in the slot. Q435's repair below sits after this point, so it never
         * applied to a device with no case id at all: the fix was made for the case that had a case and not for
         * the one that had none. The card is unreadable only when its root cannot be opened. */
        DIR *root = opendir(hb_hal_storage_root());
        if (!root) return false;
        closedir(root);
        return true;
    }
    char dir[192];
    snprintf(dir, sizeof dir, "%s/cases/%s/captures", hb_hal_storage_root(), caseid);
    DIR *d = opendir(dir);
    if (!d) {
        /* Q435 closed: cases/<id>/captures is created by the artifact writer and by nothing else, so a card that has
         * never captured has no such directory. Reading that as "the card cannot be read" refused first use on
         * a device that had just read trust.pem and token.qrt off that same card, and told the operator to
         * insert it. A missing captures directory is an empty chain; the card is unreadable only when the root
         * it is mounted at cannot be opened. */
        if (errno != ENOENT) return false;
        DIR *root = opendir(hb_hal_storage_root());
        if (!root) return false;
        closedir(root);
        return true;
    }
    struct dirent *e;
    bool named = false, retired = false;
    while ((e = readdir(d)) != NULL) {
        if (strncmp(e->d_name, "trust-key-", 10) != 0) continue;
        *any = true;
        if (!want_fp || !want_fp[0]) continue;
        /* The writer cuts the name to "trust-key-<6 hex>-<hash>.json" (a file it wrote showed it), so the
         * fingerprint is only in the record's text. A replacement record names the new one on its own line;
         * the old one appears there too, so the line is matched, not the substring. */
        char path[512];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        char line[160];
        while (fgets(line, sizeof line, f)) {
            const char *v = !strncmp(line, "fingerprint ", 12) ? line + 12
                          : !strncmp(line, "new fingerprint ", 16) ? line + 16
                          : !strncmp(line, "old fingerprint ", 16) ? line + 16 : NULL;
            if (!v || strncmp(v, want_fp, strlen(want_fp))) continue;
            const char c = v[strlen(want_fp)];
            if (c != '\n' && c != 0 && c != '\r') continue;
            if (!strncmp(line, "old ", 4)) retired = true; else named = true;
        }
        fclose(f);
    }
    closedir(d);
    /* A key a later record replaced is not the key the chain trusts now: a store rolled back to it is corrupt,
     * not trusted. The records carry no clock, so the order between "retired" and "named again" is not known:
     * a retired key that is trusted again reads as retired, and a new key has to be used instead. */
    *this_one = named && !retired;
    return true;
}

static const char *trust_key_source(uint32_t *key_id);

hb_result_t hb_trust_init(void)
{
    hb_trust_facts_t f;
    memset(&f, 0, sizeof f);
    char idbuf[16] = "";
    hb_config_get_str("trust.fp", s_fp, sizeof s_fp, "");
    hb_config_get_str("trust.pem", s_pem, sizeof s_pem, "");
    hb_config_get_str("trust.id", idbuf, sizeof idbuf, "");
    s_key_id = (uint32_t)strtoul(idbuf, NULL, 10);
    f.store_has_key = s_pem[0] && s_fp[0];
    /* Q434 closed: this read (pem empty) OR (fp set), so a store that kept the fingerprint and lost the key counted as
     * parsed, was never CORRUPT, and fell through to the first-use path - which this file's own header forbids.
     * The two halves of the store agree or the store does not parse: pem empty equals fp empty. */
    f.store_parsed = (s_pem[0] == 0) == (s_fp[0] == 0);
    bool any = false, this_one = false;
    f.card_readable = chain_scan(s_fp, &any, &this_one);
    f.chain_has_any = any;
    f.chain_has_this = this_one;
    s_state = trust_decide(&f);
    if (s_state != HB_TRUST_TRUSTED) s_pem[0] = 0;
    /* Wired here, not in the verifiers: they already ask hb_crypto_keys(), and this is the one
     * module that decides what the device trusts. */
    hb_crypto_set_key_source(trust_key_source);
    HB_LOGI("trust", "state %s", hb_trust_state_name(s_state));
    return HB_OK;
}

/* The seam hb_crypto_keys() reads: the trusted key, or nothing. */
static const char *trust_key_source(uint32_t *key_id)
{
    if (key_id) *key_id = s_key_id;
    return s_state == HB_TRUST_TRUSTED ? s_pem : NULL;
}

hb_trust_state_t hb_trust_state(void) { return s_state; }
/* 11m: there was a public accessor here, hb_trust_pem(), and nothing called it. The key does reach
 * the verifiers - hb_trust_init() installs trust_key_source() as the seam hb_crypto_keys() reads,
 * and test_trust walks that wire - so the accessor was a second door onto the same key that no
 * caller used. Removed rather than given a caller: one path to the key is the point. */
uint32_t hb_trust_key_id(void) { return s_key_id; }
const char *hb_trust_fingerprint(void) { return s_fp; }
const char *hb_trust_last_refusal(void) { return s_refusal; }

static void refuse(const char *why) { snprintf(s_refusal, sizeof s_refusal, "%s", why ? why : "refused"); }

static hb_result_t record(const char *fp, const char *old_fp, uint32_t key_id, const char *reason)
{
    char name[96];
    snprintf(name, sizeof name, "trust-key-%s.txt", fp);
    char text[512];
    int n;
    if (old_fp && old_fp[0])
        n = snprintf(text, sizeof text,
                     "trusted key replaced\nold fingerprint %s\nnew fingerprint %s\nkey id %lu\nreason %s\n",
                     old_fp, fp, (unsigned long)key_id, reason ? reason : "-");
    else
        n = snprintf(text, sizeof text,
                     "trust on first use\nfingerprint %s\nkey id %lu\nclock not recorded here\n",
                     fp, (unsigned long)key_id);
    const hb_result_t r = hb_evidence_write(name, text, (size_t)n, "trust", NULL, 0);
    if (r != HB_OK)
        refuse("refused: the trust record could not be written to the chain, so the key was not accepted");
    return r;
}

static hb_result_t store(const char *pem, const char *fp, uint32_t key_id)
{
    char idbuf[16];
    snprintf(idbuf, sizeof idbuf, "%lu", (unsigned long)key_id);
    /* Q590: when this device was taken on first use. Stored because the sentence a person reads on a device with no
     * owner has to say the date, and a page cannot invent it. Zero when the clock was not disciplined, and the page
     * then says so by leaving the date out rather than printing 1970. */
    /* Audit item 11: four keys are written and the old proof read one of them back, so a partition that filled after
     * the first write reported a key trusted with no fingerprint and no key id stored - and the next boot read a
     * trusted key with neither. Every write is proved, and the key is accepted only when all four are held. */
    const hb_result_t w1 = hb_config_set_str_proven("trust.pem", pem);
    const hb_result_t w2 = hb_config_set_str_proven("trust.fp", fp);
    const hb_result_t w3 = hb_config_set_str_proven("trust.id", idbuf);
    const int32_t when = (int32_t)hb_time_unix();
    const hb_result_t w4 = hb_config_set_i32_proven("trust.when", when);
    if (w1 != HB_OK || w2 != HB_OK || w3 != HB_OK || w4 != HB_OK) {
        s_state = HB_TRUST_CORRUPT;
        refuse("refused: the trust store did not keep every value written to it. The store is corrupt; "
               "replace the trusted key from Settings or the console.");
        return HB_ERR;
    }
    snprintf(s_pem, sizeof s_pem, "%s", pem);
    snprintf(s_fp, sizeof s_fp, "%s", fp);
    s_key_id = key_id;
    s_state = HB_TRUST_TRUSTED;
    return HB_OK;
}

hb_result_t hb_trust_offer(uint32_t key_id, const char *pem, bool confirmed)
{
    s_refusal[0] = 0;
    if (!pem || !pem[0]) { refuse("refused: no key was offered"); return HB_ERR_ARG; }
    char fp[HB_TRUST_FP_HEX + 1];
    if (!fp_of(pem, fp)) { refuse("refused: the offered key could not be hashed"); return HB_ERR; }
    (void)hb_trust_init();

    if (s_state == HB_TRUST_TRUSTED) {
        if (strcmp(fp, s_fp) == 0) return HB_OK;
        snprintf(s_refusal, sizeof s_refusal,
                 "refused: this token is signed by a different key. The device trusts %s; the token names %s. "
                 "Replacing the trusted key is a separate action, from Settings or the console.", s_fp, fp);
        return HB_ERR_STATE;
    }
    if (s_state == HB_TRUST_UNPROVISIONED) {
        if (!confirmed) {
            /* Not the first-use sentence: that one says the key is trusted from now on, and nothing
             * was trusted here. */
            refuse("refused: the key was not confirmed, so nothing was trusted. Accept it on the "
                   "device itself and it will be.");
            return HB_ERR_STATE;
        }
    } else {
        refuse(hb_trust_refusal(s_state));
        return HB_ERR_STATE;
    }
    /* A trust record belongs to a case, and a device that has just been taken out of its box has none. The first
     * offer begins one, named for what it is, and records that it did so as that case's first entry: without this
     * the first use of a new device could not be recorded at all, and an owner could not provision their own
     * device from a page. No case is opened at boot, because a case is an operator's act and a device that opens
     * one silently records into a case nobody named. */
    if (!hb_evidence_case()[0]) {
        char name[64];
        snprintf(name, sizeof name, "first use %ld", (long)hb_time_unix());
        if (hb_evidence_case_new(name) != HB_OK) {
            /* The case is opened here and the store may drop it - a store that keeps nothing, or one that is
             * full. "No case could be opened" would be false in that case: one was opened, and it did not
             * persist. The sentence says the fact the code knows, and no more than it knows. */
            refuse("refused: the case could not be recorded, so nothing was trusted");
            return HB_ERR;
        }
    }
    if (record(fp, NULL, key_id, NULL) != HB_OK) return HB_ERR;
    return store(pem, fp, key_id);
}

hb_result_t hb_trust_replace(uint32_t key_id, const char *pem, const char *reason)
{
    s_refusal[0] = 0;
    if (!pem || !pem[0]) { refuse("refused: no key was offered"); return HB_ERR_ARG; }
    if (!reason || !reason[0]) { refuse("refused: replacing a trusted key needs a reason"); return HB_ERR_ARG; }
    char fp[HB_TRUST_FP_HEX + 1];
    if (!fp_of(pem, fp)) { refuse("refused: the offered key could not be hashed"); return HB_ERR; }
    (void)hb_trust_init();
    if (s_state != HB_TRUST_TRUSTED && s_state != HB_TRUST_LOST) {
        refuse(hb_trust_refusal(s_state));
        return HB_ERR_STATE;
    }
    const char *old_fp = s_fp[0] ? s_fp : "none (the store had no key)";
    if (record(fp, old_fp, key_id, reason) != HB_OK) return HB_ERR;
    return store(pem, fp, key_id);
}
