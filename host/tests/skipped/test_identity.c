// SKIPPED, and why: queue item 2 is not implemented yet. The writer emits no unit and no case, so this
// suite is red on purpose and is kept out of host/tests/*.c so that `make tests` stays green at HEAD.
// What unskips it: hb_hal_unit_id() and the case id generator landing, and hb_evidence_write writing
// "unit" and "case" into the record plus "unit" into case.json. Then move this file back to
// host/tests/test_identity.c and delete this header - the suite is expected to pass unchanged.
// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// libs: mbedcrypto
// Queue item 2, failing direction first. Two units that both write CASE-0001 produce case files that cannot be
// told apart, and a record copied out of its directory carries nothing that says which device observed it. This
// suite asks the writer for the two fields that answer that - the unit and the case, in the record itself - and
// it fails against the tree as it stands, because neither field exists yet.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_evidence.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static bool file_has(const char *path, const char *needle)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char buf[2048];
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    return strstr(buf, needle) != NULL;
}

int main(void)
{
    const char *root = "/tmp/hb-identity-test";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-0001", "identity") == HB_OK);

    char sha[65] = {0};
    const char payload[] = "identity record";
    check("a record is written",
          hb_evidence_write("identity.txt", payload, sizeof payload - 1, "test", sha, sizeof sha) == HB_OK);

    /* The metadata file is content-addressed by the artifact digest, so the name carries the first 16 hex of it. */
    char meta[256];
    snprintf(meta, sizeof meta, "%s/cases/CASE-0001/metadata/identity-%.16s.json.json", root, sha);
    check("the record exists", file_has(meta, "\"sha256\""));
    check("the record names the unit that wrote it", file_has(meta, "\"unit\":\""));
    check("the record names the case it belongs to", file_has(meta, "\"case\":\""));
    check("case.json names the unit", file_has("/tmp/hb-identity-test/cases/CASE-0001/case.json", "\"unit\":\""));

    printf("test_identity: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
