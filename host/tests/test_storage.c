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

    /* A8: is there room, and was the volume measurable at all. The web upload's reserve guard used to sit inside
     * `usage == HB_OK && total > used`, so a volume the HAL could not measure skipped it - the one failure the reserve
     * exists to prevent, reached by the failure of the measurement. "I could not measure it" is not "there is room". */
    {
        uint32_t free_kb = 1234;
        check("an unmeasurable volume is not a volume with room",
              hb_store_room(HB_ERR, 0, 0, 64, &free_kb) == HB_ROOM_UNMEASURED);
        check("and it does not hand back a free-space figure", free_kb == 0);
        free_kb = 1234;
        check("a volume that reports no size is unmeasured too",
              hb_store_room(HB_OK, 3900, 0, 64, &free_kb) == HB_ROOM_UNMEASURED);
        /* N3: a card that was measured and is full used to be answered UNMEASURED, so a client filling the card was
         * told the volume could not be measured and the operator was sent looking for a dead bus. Unmeasured is the
         * HAL's silence; a full card is a full card. */
        check("a volume whose used is the whole card is full",
              hb_store_room(HB_OK, 3900, 3900, 64, &free_kb) == HB_ROOM_FULL);
        check("and so is one whose used is past its total",
              hb_store_room(HB_OK, 4000, 3900, 64, &free_kb) == HB_ROOM_FULL);
        free_kb = 0;
        check("a measured volume inside the reserve is short",
              hb_store_room(HB_OK, 3840, 3900, 64, &free_kb) == HB_ROOM_SHORT);
        check("and it says how much is free", free_kb == 60);
        check("a measured volume with room is room",
              hb_store_room(HB_OK, 3000, 3900, 64, &free_kb) == HB_ROOM_OK);
        check("and it says how much is free", free_kb == 900);
    }

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
