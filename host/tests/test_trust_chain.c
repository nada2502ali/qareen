// deps: ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../tests/stub_sys_delay.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q521 closed: the trust scan against what the real writer wrote, not against a file this suite built by hand.
//
// test_trust feeds the scan a fixture, and a fixture that matches what the scan expects certifies the scan. For a
// while that fixture carried a name the writer never produces, so a device that had trusted a key read its store as
// corrupt after the next boot and the suite stayed green. Here nothing is hand-built: hb_evidence_write files the
// record, hb_trust_init scans it, and the state is read after a simulated restart (hb_trust_init again, which re-reads
// the store and the card). A corrupt store is also a dead end: replace refuses from it, so the assertions are on
// the state and on whether replace can run.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "hb_trust.h"
#include "hb_evidence.h"
#include "hb_config.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    const char *root = "/tmp/hb-trust-chain";
    char cmd[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases %s/chain", root, root, root);
    if (system(cmd) != 0) return 1;
    setenv("HB_CARD_ROOT", root, 1);
    check("init", hb_evidence_init() == HB_OK);
    check("a case opens", hb_evidence_case_new("trust-chain") == HB_OK);

    (void)hb_trust_init();
    check("a new device is not provisioned", hb_trust_state() == HB_TRUST_UNPROVISIONED);
    check("first use is accepted", hb_trust_offer(7, "KEY-A", true) == HB_OK);
    char fp_a[HB_TRUST_FP_HEX + 1];
    snprintf(fp_a, sizeof fp_a, "%s", hb_trust_fingerprint());

    check("after a restart the key is trusted, read off what the writer wrote",
          hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_TRUSTED);
    check("the same fingerprint is held", strcmp(hb_trust_fingerprint(), fp_a) == 0);

    check("replace is possible after a restart", hb_trust_replace(8, "KEY-B", "rotated") == HB_OK);
    check("after another restart the new key is trusted, not corrupt",
          hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_TRUSTED);
    check("and it is the new fingerprint", strcmp(hb_trust_fingerprint(), fp_a) != 0);

    /* The store keeps the old key while the chain names the new one: a record the store cannot match is corrupt,
     * and replace refuses from there - the dead end the scan used to put a good device in. */
    hb_config_set_str("trust.pem", "KEY-A");
    hb_config_set_str("trust.fp", fp_a);
    check("a store that names the replaced key is corrupt", hb_trust_init() == HB_OK && hb_trust_state() == HB_TRUST_CORRUPT);
    check("replace refuses from corrupt", hb_trust_replace(9, "KEY-C", "x") != HB_OK);

    printf("test_trust_chain: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
