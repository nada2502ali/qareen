// deps: (none: hb_keys.h is a header of constants)
// Q89 closed/Q90. Two facts the tree got wrong and can check without mbedtls: the two
// development keys must not share an id (they did, both 1u, and the evidence head
// was then verified against the EC manifest key with RSA-PSS settings, so it could
// never verify), and each id must name exactly one key.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_keys.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    check("the manifest key has its own id", HB_KEY_MANIFEST_DEV != HB_KEY_EVIDENCE_DEV);
    check("the manifest key id is not zero", HB_KEY_MANIFEST_DEV != 0);
    check("the evidence key id is not zero", HB_KEY_EVIDENCE_DEV != 0);
    check("the manifest PEM is a public key",
          strstr(HB_KEY_MANIFEST_DEV_PEM, "BEGIN PUBLIC KEY") != NULL);
    check("the evidence PEM is a public key",
          strstr(HB_KEY_EVIDENCE_DEV_PEM, "BEGIN PUBLIC KEY") != NULL);
    check("the two PEMs are different keys",
          strcmp(HB_KEY_MANIFEST_DEV_PEM, HB_KEY_EVIDENCE_DEV_PEM) != 0);
    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
