// deps: ../../components/qareen/src/core/hb_caps.c ../../components/qareen/boards/hb_board_profile.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
/* The Files app against the storage the firmware actually has.
 *
 * Why this file exists: hb_caps.c answered availability for "files" from the manifest's HB_DEV_SD bit. That bit is
 * a hardware fact - the board has a slot - and it is not a claim that anything can be mounted: the tree has no
 * sdmmc, sdspi or ff_diskio path, so on every board with a slot the launcher offered a Files app whose storage could
 * not exist (Q458). The gate is now the mount that succeeded, and this suite is what holds the two states apart:
 * mounted follows the manifest, absent withholds the app whatever the manifest says.
 *
 * The manifest bit is read rather than assumed, because the suite must pass on a board without a slot too - what it
 * asserts there is that the runtime fact never makes an app appear, only disappear.
 */
#include "hb_caps.h"
#include "hb_board_profile.h"
#include <stdio.h>

extern void stub_storage_set(bool mounted, uint32_t used_kb, uint32_t total_kb);

static int failures;
static int checks;

static void expect(const char *what, int ok)
{
    checks++;
    if (!ok) { printf("FAIL %s\n", what); failures++; }
}

int main(void)
{
    const int slot = hb_caps_has(HB_DEV_SD) ? 1 : 0;

    stub_storage_set(true, 1300000, 3900000);
    expect("with storage mounted, files is offered exactly where the manifest declares a slot",
           hb_caps_app_available("files") == slot);

    stub_storage_set(false, 0, 0);
    expect("with storage absent, files is withheld even where the manifest declares a slot",
           !hb_caps_app_available("files"));
    expect("a software-only app is unaffected by the storage state", hb_caps_app_available("settings"));

    /* The count the launcher's note reads is the same predicate: an app the page withholds is an app the note
     * counts, or the two disagree about what this board has. */
    stub_storage_set(true, 1300000, 3900000);
    const size_t mounted_hidden = hb_caps_hidden_count();
    stub_storage_set(false, 0, 0);
    expect("the hidden count moves with the mount", hb_caps_hidden_count() == mounted_hidden + (slot ? 1 : 0));

    stub_storage_set(true, 1300000, 3900000);
    if (!failures) printf("test_caps_avail: %d checks, 0 failed\n", checks);
    return failures ? 1 : 0;
}
