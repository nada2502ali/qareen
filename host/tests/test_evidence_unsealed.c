// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// caps: C38 — the record path on a device with no key, which is the state every board is in until a station exists.
// Q652 part 3: a device with no eFuse HMAC key writes its records unsealed and says so in the record's own bytes.
// This suite is the same writer as test_evidence with one difference: no HB_SEAL_TEST_KEY, so hb_seal_key_present()
// answers false and the unsealed path is the one that runs. The suite that defines the test key cannot reach this
// path, and a test that stubbed the key query would be proving its own stub.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <stdbool.h>
#include "hb_evidence.h"
#include "hb_record.h"
#include "hb_seal.h"
#include "hb_seal_key.h"
#include "stub_hal.h"

static int s_pass, s_fail;

/* The key source, answered the way an unprovisioned board answers it. The device read lives in hb_efuse_key.c, which a
 * host cannot run; test_seal_key.c defines this same function for the same reason, and what it proves there is the
 * mapping from a key refusal to a container refusal. Here the answer is the one every board gives until a station
 * exists, and what is asserted is what the writer does with it - not what the eFuse would have said. */
hb_seal_key_result_t hb_seal_key_read(uint32_t key_id, uint8_t out[HB_SEAL_KEY_BYTES])
{
    (void)key_id;
    (void)out;
    return HB_SEAL_KEY_UNPROVISIONED;
}

static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    const char *root = "/tmp/hb-evidence-unsealed";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    /* The configuration this suite exists to measure: no key on this device. */
    check("this build has no seal key", !hb_seal_key_present(HB_SEAL_KEY_ID));

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9100", "unsealed case") == HB_OK);

    const char *bytes = "a capture nobody signed\n";
    char sha[65] = "";
    const hb_result_t w = hb_evidence_write("note.txt", bytes, strlen(bytes), "test", sha, sizeof sha);
    check("a write with no key is written, not refused", w == HB_OK);
    if (w != HB_OK) printf("  (write returned %d: %s)\n", (int)w, hb_result_name(w));

    /* The writer's file name is the writer's business: the directory is read rather than predicted, so this suite does
     * not test its own arithmetic about how a stem is cut. */
    char path[512] = "";
    {
        char dir[512];
        snprintf(dir, sizeof dir, "%s/cases/CASE-9100/metadata", root);
        DIR *d = opendir(dir);
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (e->d_name[0] == '.') continue;
                snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
                break;
            }
            closedir(d);
        }
    }
    static uint8_t rec[8192];
    size_t n = 0;
    FILE *f = path[0] ? fopen(path, "rb") : NULL;
    if (f) { n = fread(rec, 1, sizeof rec, f); fclose(f); }
    check("the metadata file exists", n > 0);
    check("and it is a plaintext record, not a sealed one", hb_record_kind(rec, n) == HB_RECORD_KIND_PLAINTEXT);
    {
        rec[n < sizeof rec ? n : sizeof rec - 1] = 0;
        const char *t = (const char *)rec;
        check("the record says it is not sealed", strstr(t, "\"seal\":\"none\"") != NULL);
        check("and says why", strstr(t, "\"seal_why\":\"not provisioned\"") != NULL);
        check("it does not claim to be sealed", strstr(t, "\"seal\":\"sealed\"") == NULL);
    }

    /* The reader: the same bytes come back as a record, and the caller is told which kind it got. */
    {
        static uint8_t body[8192];
        size_t blen = 0;
        uint32_t kid = 1;
        const hb_record_result_t ar = hb_record_accept(rec, n, body, sizeof body - 1, &blen, &kid);
        check("the reader accepts it as an unsealed record", ar == HB_RECORD_OK);
        check("the body is the record's own bytes", blen == n && memcmp(body, rec, n) == 0);
        check("and no key id is claimed for it", kid == 0);
    }

    /* A plaintext body that does not say what it is stays refused by name: the rule is "this record says what it is",
     * not "this file is JSON". */
    {
        static uint8_t body[256];
        size_t blen = 0;
        uint32_t kid = 0;
        const char *loose = "{\"file\":\"x\",\"bytes\":1}\n";
        check("plaintext that does not say it is unsealed is still refused",
              hb_record_accept((const uint8_t *)loose, strlen(loose), body, sizeof body, &blen, &kid)
                  == HB_RECORD_ERR_PLAINTEXT);
    }

    printf("test_evidence_unsealed: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
