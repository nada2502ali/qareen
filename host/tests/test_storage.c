// deps: ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// libs: mbedcrypto
// Q88: a mount failure used to be answered by formatting the evidence volume, and
// the format was invisible. The rule is now that only a blank volume may be
// formatted. The FAT call itself is device code, so what the host can pin is the
// rule and the state names the screen shows.
#include <stdio.h>
#include <string.h>
#include "hb_hal.h"
#include "hb_store.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    check("a blank volume may be formatted", hb_storage_may_format(true));
    check("a volume with a filesystem may not", !hb_storage_may_format(false));

    // The four states must be distinguishable: a screen that cannot tell "formatted
    // because blank" from "refused because damaged" tells the person nothing.
    const hb_storage_state_t all[] = { HB_STORAGE_ABSENT, HB_STORAGE_MOUNTED,
                                       HB_STORAGE_FORMATTED, HB_STORAGE_DAMAGED };
    for (size_t i = 0; i < 4; i++)
        for (size_t j = i + 1; j < 4; j++)
            check("states are distinct values", all[i] != all[j]);
    check("damaged is not reported as mounted", HB_STORAGE_DAMAGED != HB_STORAGE_MOUNTED);
    check("absent is the zero value, so a static starts honest", HB_STORAGE_ABSENT == 0);

    /* The upload path's confinement, answered by test rather than by reading: a remote
     * client's file name can only ever land inside the directory it is joined to. This
     * was a static in hb_web.c, so the only thing between a permanent bearer token and the
     * evidence chain, the store or the manifest was code no test could call. */
    check("a plain name is allowed", hb_store_name_ok("token.qrt"));
    check("traversal with .. is refused", !hb_store_name_ok("../manifest.bin"));
    check("traversal in the middle is refused", !hb_store_name_ok("a/../b"));
    check("an absolute path is refused", !hb_store_name_ok("/etc/passwd"));
    check("a backslash separator is refused", !hb_store_name_ok("a\\b"));
    check("the directory itself is refused", !hb_store_name_ok("."));
    check("the parent directory is refused", !hb_store_name_ok(".."));
    check("an empty name is refused", !hb_store_name_ok(""));
    check("a name over 64 bytes is refused",
          !hb_store_name_ok("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    check("a space is refused", !hb_store_name_ok("a b"));
    /* This vector used to assert that the check refuses "a\0/../b". It cannot: a C string ends
     * at the NUL, so the name in hand is "a" and the rest of the literal is not part of it.
     * The smuggle is impossible because the bytes cannot be carried, not because the function
     * sees them, and the check says which of the two it is proving. */
    check("a NUL ends the name, so nothing after it is carried",
          strlen("a\0/../b") == 1 && hb_store_name_ok("a\0/../b"));

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
