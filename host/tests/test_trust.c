// deps: ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_crypto.c ../tests/stub_hal.c ../tests/stub_log.c
// libs: mbedcrypto
// C01: the trust-on-first-use state table, and the sentences a person reads.
//
// The table is the part that decides whether a device with a wiped store re-learns a root from
// whoever asks first, so the rows are asserted one at a time and named by what they are, not by
// an index. The strings are asserted verbatim because the operator reads them and because the
// no-card refusal has to name the card: a refusal a person cannot act on is not a refusal.
#include <stdio.h>
#include <string.h>
#include "hb_trust.h"
#include "hb_evidence.h"
#include "hb_config.h"
#include "hb_hal.h"
#include "hb_crypto.h"
#include "stub_hal.h"
#include <stdlib.h>

/* stub_hal.c defines this and test_store_proofs.c declares it; this suite calls it too (the dropped-write
 * row), and a call with no declaration is what strict-compile was red on - the CI compiler refuses it and this
 * one only warns. */
void stub_config_drop_writes_for(const char *key);

/* The store's chain writer, stubbed so its failure can be provoked and so the record it writes
 * lands as a file in the temp root the scan reads. The store itself is the real one; only the
 * card side is a fixture, which is what makes the loss row reachable: a key in NVS with no
 * record on the card, and a record on the card with no key in NVS. */
static bool s_chain_fails;
static int s_chain_writes;

/* The two calls hb_trust.c makes on the evidence module: the first offer opens the case it records into. This
 * suite tests the trust store, not the evidence module - it already stubs the writer for the same reason - so the
 * case is whatever this stub says it is, and beginning one always succeeds. */
static char s_stub_case[64];
const char *hb_evidence_case(void) { return s_stub_case; }
hb_result_t hb_evidence_case_new(const char *name)
{
    (void)name;
    snprintf(s_stub_case, sizeof s_stub_case, "%s", "CASE-FIRST-USE");
    return HB_OK;
}
hb_result_t hb_evidence_write(const char *name, const void *d, size_t n, const char *src, char *sha, size_t shan)
{
    (void)src; (void)sha; (void)shan;
    if (s_chain_fails) return HB_ERR;
    char caseid[64] = "";
    hb_config_get_str("case", caseid, sizeof caseid, "");
    char path[384];
    /* The real writer's shape (hb_evidence.c): "trust-key-<64 hex>.txt" lands as trust-key-<6 hex>-<16 hex>.json
     * with the text inside. A fixture that kept the full name was the reason the scan was never found wrong. */
    snprintf(path, sizeof path, "%s/cases/%s/captures/%.16s-%016x.json", hb_hal_storage_root(), caseid, name, 0x1234u + s_chain_writes);
    FILE *f = fopen(path, "wb");
    if (!f) { printf("  (fixture: could not write %s)\n", path); return HB_ERR; }
    fwrite(d, 1, n, f);
    fclose(f);
    s_chain_writes++;
    return HB_OK;
}

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* A compound literal is an lvalue in C99, so its address is a fact set the call can read. */
#define FACTS(has_key, parsed, card, any, this_one) \
    (&(hb_trust_facts_t){ (has_key), (parsed), (card), (any), (this_one) })

/* 11j: the truth table is driven through the store's public path, not through its decision
 * function. The store reads its facts from the config layer and the chain from the card, so the
 * fixture feeds both and reads the state the store lands in - which is what the product does. */
static char g_dir[320];

static void card_clear(void)
{
    char cmd[420];
    snprintf(cmd, sizeof cmd, "rm -f '%s'/trust-key-*", g_dir);
    if (system(cmd) != 0) { printf("  FAIL could not clear the chain fixture\n"); s_fail++; }
}

static void card_record(const char *fp)
{
    char path[420];
    /* The name the real writer gives it, seen on a file it wrote: the fingerprint is cut to six characters and a
     * hash follows. The fingerprint is only in the record's text, so that is where the scan has to look. */
    snprintf(path, sizeof path, "%s/trust-key-%.6s-0123456789abcdef.json", g_dir, fp);
    FILE *f = fopen(path, "wb");
    if (!f) { printf("  FAIL could not write the chain fixture\n"); s_fail++; return; }
    fprintf(f, "trust on first use\nfingerprint %s\n", fp);
    fclose(f);
}

/* pem and fp are the store's two strings; the store calls a store with a pem and no fp "would not
 * parse", which is the row that must never read as empty. */
static hb_trust_state_t state_after(const char *pem, const char *fp, const char *chain_fp)
{
    hb_config_set_str("trust.pem", pem);
    hb_config_set_str("trust.fp", fp);
    card_clear();
    if (chain_fp != NULL) card_record(chain_fp);
    hb_trust_init();
    return hb_trust_state();
}

/* C01 restart: the whole thing the product does, in the order it does it. Offer a key through the
 * first-use path, then drop what the module keeps in RAM and re-open the store, which is what a
 * power cycle does. A device that accepted a key at first use and reports it lost at the next boot is
 * the worst state this feature has - worse than a refusal, because the operator has already confirmed
 * the key and been told it was trusted. The PEM is longer than any short field so a truncated store
 * shows up here rather than on a card in someone's hand. */
static void test_restart_keeps_the_key(void)
{
    /* 119 bytes: a header, one body line and a footer. It is short because the suite's config stub
     * holds strings in 128 bytes (stub_hal.c), and a longer key is truncated by the stub rather than
     * by the store - which the store then catches, correctly, as a store that did not keep what was
     * written. A real key is ~450 bytes and this suite cannot hold one; that is a gap in the stub,
     * raised as its own row, not something to paper over by pretending the key is short. */
    const char *pem =
        "-----BEGIN PUBLIC KEY-----\n"
        "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEA0Z3VS5JJcds3xfn/ygWq\n"
        "-----END PUBLIC KEY-----\n";
    char fp[HB_TRUST_FP_HEX + 1] = "";
    /* First use means a device that has never been provisioned: an empty store and an empty card.
     * The rows above leave both full, and offering a key to a device that already trusts one is a
     * different action (replacement), which is refused on purpose. */
    hb_config_set_str("trust.pem", "");
    hb_config_set_str("trust.fp", "");
    card_clear();
    hb_trust_init();
    check("the device starts this row unprovisioned", hb_trust_state() == HB_TRUST_UNPROVISIONED);
    check("the offered key can be fingerprinted", hb_trust_fingerprint_of(pem, fp) == HB_OK);
    check("first use accepts a confirmed key", hb_trust_offer(7, pem, true) == HB_OK);
    check("and the device is trusted", hb_trust_state() == HB_TRUST_TRUSTED);

    /* The restart: the module keeps nothing across it. hb_trust_init() reads every fact it decides
     * on back out of the store and the card, so this is the boot path with the RAM state gone; the
     * store behind it is the fixture's, which is the only part of a power cycle a test can stage. */
    hb_trust_init();
    check("a restart keeps the device trusted", hb_trust_state() == HB_TRUST_TRUSTED);
    check("a restart keeps the key id", hb_trust_key_id() == 7);
    check("a restart keeps the fingerprint", strcmp(hb_trust_fingerprint(), fp) == 0);
    if (s_fail) printf("  (after restart: %s, refusal: %s)\n", hb_trust_state_name(hb_trust_state()),
                       hb_trust_last_refusal());

    /* A key of the length a signer actually hands out: ~450 bytes, header, six body lines, footer.
     * The store holds it whole, the chain records it, and it survives the restart. This is the row the
     * 128-byte stub made impossible to write. */
    {
        char real[640];
        int n = snprintf(real, sizeof real, "-----BEGIN PUBLIC KEY-----\n");
        for (int i = 0; i < 6; i++)
            n += snprintf(real + n, sizeof real - (size_t)n,
                          "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEA0Z3VS5JJcds3xfn/ygWq\n");
        snprintf(real + n, sizeof real - (size_t)n, "-----END PUBLIC KEY-----\n");
        char rfp[HB_TRUST_FP_HEX + 1] = "";
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        card_clear();
        hb_trust_init();
        check("a key of real length can be fingerprinted", hb_trust_fingerprint_of(real, rfp) == HB_OK);
        check("a key of real length is accepted at first use", hb_trust_offer(9, real, true) == HB_OK);
        hb_trust_init();
        check("a key of real length survives a restart", hb_trust_state() == HB_TRUST_TRUSTED);
        check("and keeps its fingerprint", strcmp(hb_trust_fingerprint(), rfp) == 0);
    }

    /* A key past what the store can hold is refused, not half stored and reported as trusted. The
     * limit here is the store's own, HB_CONFIG_STR_MAX (2048) - so the key has to be longer than that,
     * and this one used to be 1970 bytes: it was refused only because the prover read back into 128,
     * which made the check pass for the wrong reason for as long as the buffer was wrong. */
    {
        static char big[3200];
        int n = snprintf(big, sizeof big, "-----BEGIN PUBLIC KEY-----\n");
        for (int i = 0; i < 45; i++)
            n += snprintf(big + n, sizeof big - (size_t)n,
                          "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEA0Z3VS5JJcds3xfn/ygWq\n");
        snprintf(big + n, sizeof big - (size_t)n, "-----END PUBLIC KEY-----\n");
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        card_clear();
        hb_trust_init();
        check("a key too long for the store is refused", hb_trust_offer(7, big, true) != HB_OK);
        check("and the device does not claim to trust it", hb_trust_state() != HB_TRUST_TRUSTED);
    }
}

int main(void)
{
    /* The fixture's card root, made once: stub_hal fixes the path, so the fixture writes where the
     * scan reads. */
    {
        const char *root = hb_hal_storage_root();
        char cmd[420];
        snprintf(g_dir, sizeof g_dir, "%s/cases/case-1/captures", root);
        snprintf(cmd, sizeof cmd, "mkdir -p '%s'", g_dir);
        if (system(cmd) != 0) { printf("  FAIL could not make the case dir\n"); s_fail++; }
        hb_config_set_str("case", "case-1");
    }

    // ---- first use: nothing anywhere
    check("a fresh device is never provisioned", state_after("", "", NULL) == HB_TRUST_UNPROVISIONED);
    // ---- trusted: the store has the key and the chain records that same fingerprint
    check("a store the chain agrees with is trusted",
          state_after("PEM-A", "FP-A", "FP-A") == HB_TRUST_TRUSTED);
    // ---- a key nobody recorded
    check("a key the chain does not record is corrupt",
          state_after("PEM-A", "FP-A", NULL) == HB_TRUST_CORRUPT);
    check("a key the chain records under a different fingerprint is corrupt",
          state_after("PEM-A", "FP-A", "FP-B") == HB_TRUST_CORRUPT);
    // ---- loss, which is the row this whole design exists for
    check("an empty store on a device the chain says was provisioned is loss",
          state_after("", "", "FP-A") == HB_TRUST_LOST);
    // ---- a store that will not parse is never read as empty
    check("a store that will not parse is corrupt even with no chain record",
          state_after("PEM-A", "", NULL) == HB_TRUST_CORRUPT);
    check("a store that will not parse is corrupt even with a chain record",
          state_after("PEM-A", "", "FP-A") == HB_TRUST_CORRUPT);
    // ---- no card outranks everything: the chain is the authority and it cannot be read
    {
        char cmd[420];
        /* Q435 closed: this used to remove only cases/<id>/captures, which is a card that has never captured, not a card
         * that cannot be read - and the device now says so. An unreadable card is a root that cannot be opened,
         * so the fixture takes the root away and puts it back below. */
        snprintf(cmd, sizeof cmd, "rm -rf '%s'", hb_hal_storage_root());
        if (system(cmd) != 0) { printf("  FAIL could not remove the card root\n"); s_fail++; }
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        hb_trust_init();
        check("no card outranks first use", hb_trust_state() == HB_TRUST_NO_CARD);
        hb_config_set_str("trust.pem", "PEM-A");
        hb_config_set_str("trust.fp", "FP-A");
        hb_trust_init();
        check("no card outranks a trusted store", hb_trust_state() == HB_TRUST_NO_CARD);
        hb_config_set_str("trust.fp", "");
        hb_trust_init();
        check("no card outranks a corrupt store", hb_trust_state() == HB_TRUST_NO_CARD);
        /* Put the card back for the rest of the suite. */
        snprintf(cmd, sizeof cmd, "mkdir -p '%s'", g_dir);
        if (system(cmd) != 0) { printf("  FAIL could not restore the case dir\n"); s_fail++; }
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        hb_trust_init();
    }

    // ---- Q435 closed: a card that has never captured is a readable card with an empty chain, not a missing card
    {
        char cmd[420];
        snprintf(cmd, sizeof cmd, "rm -rf '%s'", g_dir);
        if (system(cmd) != 0) { printf("  FAIL could not remove the captures dir\n"); s_fail++; }
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        hb_trust_init();
        check("a card that has never captured is not 'no card'",
              hb_trust_state() == HB_TRUST_UNPROVISIONED);
        // ---- Q434 closed: the two halves of the store agree or the store does not parse
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "FP-A");
        hb_trust_init();
        check("a store that kept the fingerprint and lost the key is corrupt, not first use",
              hb_trust_state() == HB_TRUST_CORRUPT);
        snprintf(cmd, sizeof cmd, "mkdir -p '%s'", g_dir);
        if (system(cmd) != 0) { printf("  FAIL could not restore the captures dir\n"); s_fail++; }
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        hb_trust_init();
    }

    // ---- only the two allowed states have no refusal
    check("first use has no refusal sentence", hb_trust_refusal(HB_TRUST_UNPROVISIONED) == NULL);
    check("trusted has no refusal sentence", hb_trust_refusal(HB_TRUST_TRUSTED) == NULL);
    check("loss has a refusal", hb_trust_refusal(HB_TRUST_LOST) != NULL);
    check("corruption has a refusal", hb_trust_refusal(HB_TRUST_CORRUPT) != NULL);
    const char *nocard = hb_trust_refusal(HB_TRUST_NO_CARD);
    check("no card has a refusal", nocard != NULL);
    check("the no-card refusal names the card", nocard && strstr(nocard, "card") != NULL);
    check("the no-card refusal says what to do",
          nocard && strstr(nocard, "insert") != NULL);
    check("the loss refusal names where the fix lives",
          strstr(hb_trust_refusal(HB_TRUST_LOST), "Settings") != NULL);
    check("the corruption refusal names where the fix lives",
          strstr(hb_trust_refusal(HB_TRUST_CORRUPT), "Settings") != NULL);
    check("the corruption refusal says it will not re-learn",
          strstr(hb_trust_refusal(HB_TRUST_CORRUPT), "will not learn a new key") != NULL);

    const char *first = hb_trust_first_use_sentence();
    check("the first-use sentence says nothing has been verified",
          strstr(first, "Never verified a token") != NULL);
    check("the first-use sentence says what will be trusted and from when",
          strstr(first, "Trusted from now on") != NULL);
    check("the first-use sentence names the thing to compare",
          strstr(first, "signer prints") != NULL);

    // ---- the store, against a temp root, with the chain record on the card
    {
        /* The harness's own card path: stub_hal fixes it, so the fixture writes where the scan
         * reads. A trust store that lives on the card is tested against files on a card. */
        const char *root = hb_hal_storage_root();
        char dir[320], cmd[400];
        snprintf(dir, sizeof dir, "%s/cases/case-1/captures", root);
        snprintf(cmd, sizeof cmd, "mkdir -p '%s'", dir);
        if (system(cmd) != 0) { printf("  FAIL could not make the case dir\n"); s_fail++; }
        hb_config_set_str("case", "case-1");

        (void)hb_trust_init();
        check("an empty store with no record is first use", hb_trust_state() == HB_TRUST_UNPROVISIONED);
        check("first use is refused without a confirmation",
              hb_trust_offer(7, "PEM-A", false) == HB_ERR_STATE && s_chain_writes == 0);
        /* The claim "Trusted from now on" is only true after the operator confirms, so the refusal
         * may not print it, and it has to say what did happen: nothing was trusted. */
        check("an unconfirmed offer does not claim the key is trusted",
              strstr(hb_trust_last_refusal(), "from now on") == NULL);
        check("an unconfirmed offer says nothing was trusted",
              strstr(hb_trust_last_refusal(), "nothing was trusted") != NULL);
        s_chain_fails = true;
        check("a chain write that fails refuses the install", hb_trust_offer(7, "PEM-A", true) != HB_OK);
        check("and the store still holds no key",
              hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_UNPROVISIONED);
        check("the refusal says the record could not be written",
              strstr(hb_trust_last_refusal(), "could not be written to the chain") != NULL);
        s_chain_fails = false;
        check("a confirmed first use is accepted", hb_trust_offer(7, "PEM-A", true) == HB_OK);
        check("the state is trusted", hb_trust_state() == HB_TRUST_TRUSTED);
        check("the chain record was written once", s_chain_writes == 1);
        {
            /* The row is not closed until a verifier reads the store: hb_crypto_keys() is what
             * the manifest, the head and the token checks all ask, so this is the wire. */
            const hb_pubkey_t *keys[8];
            const size_t nk = hb_crypto_keys(keys, 8);
            bool found = false;
            for (size_t i = 0; i < nk; i++)
                if (keys[i]->key_id == 7 && strcmp(keys[i]->pem, "PEM-A") == 0) found = true;
            check("a verifier reads the trusted key through hb_crypto_keys()", found);
        }
        const int writes_after_first = s_chain_writes;
        check("the same key again is accepted without a second record",
              hb_trust_offer(7, "PEM-A", false) == HB_OK && s_chain_writes == writes_after_first);
        check("a different key is refused, naming both fingerprints",
              hb_trust_offer(9, "PEM-B", true) == HB_ERR_STATE &&
              strstr(hb_trust_last_refusal(), "different key") != NULL);
        check("and the store is unchanged", hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_TRUSTED);

        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        check("an emptied store on a recorded device is loss",
              hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_LOST);
        check("loss refuses an offer", hb_trust_offer(7, "PEM-A", true) == HB_ERR_STATE);
        check("loss is not re-learned", hb_trust_state() == HB_TRUST_LOST);
        check("replacement needs a reason", hb_trust_replace(7, "PEM-A", "") == HB_ERR_ARG);
        check("replacement from loss is the way back",
              hb_trust_replace(7, "PEM-A", "signing key rotated") == HB_OK);
        check("and the state is trusted again",
              hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_TRUSTED);
        check("replacement wrote its record", s_chain_writes == writes_after_first + 1);
        {
            /* 11p: the record comes before the replacement. A card that cannot take it leaves the old key. */
            char before[HB_TRUST_FP_HEX + 1];
            snprintf(before, sizeof before, "%s", hb_trust_fingerprint());
            s_chain_fails = true;
            check("an unwritable record refuses the replacement", hb_trust_replace(9, "PEM-C", "rotated") != HB_OK);
            s_chain_fails = false;
            check("and the old key is still the one held",
                  hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_TRUSTED && strcmp(hb_trust_fingerprint(), before) == 0);
        }
        if (s_fail) printf("  (state now: %s, refusal: %s)\n", hb_trust_state_name(hb_trust_state()),
                           hb_trust_last_refusal());
        /* The 18 Dec audit, item 11: four keys are written and the old proof read one of them back, so a store that
         * kept the key and dropped the fingerprint or the key id reported the device as trusting a key it could not
         * name - and the next boot read a trusted key with neither. A store that drops every write cannot show this,
         * because the key itself never lands and the old read-back refuses for the wrong reason; the stub drops one
         * named key instead, which is what a partition filling after the first write does. */
        static const char *const DROPPED[] = { "trust.fp", "trust.id", "trust.when" };
        for (size_t i = 0; i < sizeof DROPPED / sizeof DROPPED[0]; i++) {
            hb_config_set_str("trust.pem", "");
            hb_config_set_str("trust.fp", "");
            hb_config_set_str("trust.id", "");
            hb_config_set_i32("trust.when", 0);
            card_clear();
            hb_trust_init();
            stub_config_drop_writes_for(DROPPED[i]);
            check("a key whose store dropped one of its four values is refused",
                  hb_trust_offer(7, "PEM-A", true) != HB_OK);
            check("and the device does not report it trusted", hb_trust_state() != HB_TRUST_TRUSTED);
            stub_config_drop_writes_for("");
        }
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        hb_config_set_str("trust.id", "");
        hb_config_set_i32("trust.when", 0);
        card_clear();
        hb_trust_init();
        check("and a store that keeps all four accepts the same key", hb_trust_offer(7, "PEM-A", true) == HB_OK);
        check("and the device reports it trusted", hb_trust_state() == HB_TRUST_TRUSTED);

        /* The rows below stage their own unprovisioned device; this block leaves all four keys written, so it puts
         * the store back to the shape they expect rather than letting the next row start from a trusted device. */
        hb_config_set_str("trust.pem", "");
        hb_config_set_str("trust.fp", "");
        hb_config_set_str("trust.id", "");
        hb_config_set_i32("trust.when", 0);
        card_clear();
        hb_trust_init();

        test_restart_keeps_the_key();
        snprintf(cmd, sizeof cmd, "rm -rf '%s/cases/case-1'", root);
        if (system(cmd) != 0) { printf("  FAIL could not clean the temp root\n"); s_fail++; }
    }

    printf("test_trust: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
