// deps: ../../components/qareen/src/core/hb_bootline.c ../../components/qareen/src/core/hb_bootid.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// Item 6: the boot line says which image and which boot.
//
// A log copied off a device could not say which build produced it or which boot it came from, so two reports from two
// images read the same. The line is written by hb_boot_line_log() and read here out of the ring, which is what a person
// reading the page reads: the format string is not the line, and a line long enough to be cut by HB_MSG_LEN loses exactly
// the two fields the row is about.
//
// The boot id on a host build is 0 by design - a host run has no boots - so this asserts the line carries the id this
// process reads, not that the id looks like one. A check on the shape of a value passes when the value is the wrong one.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include "hb_log.h"
#include "hb_bootline.h"
#include "hb_build.h"
#include "hb_sys.h"
#include "hb_types.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    const char *root = "/tmp/hb-boot-line";
    char cmd[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/logs", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    hb_log_init();

    hb_boot_line_log("cardputer", "full", 7);

    hb_log_entry_t e;
    if (!hb_log_get(0, &e)) {
        printf("  FAIL the boot line was not logged\ntest_boot_line: 0 passed, 1 failed\n");
        return 1;
    }
    const char *msg = e.msg;

    char want[96];
    snprintf(want, sizeof want, "build %s", HB_BUILD_COMMIT);
    check("the line names the build it was compiled from", strstr(msg, want) != NULL);
    if (HB_BUILD_DIRTY)
        check("a dirty build says so", strstr(msg, "-dirty") != NULL);
    else
        check("a clean build does not claim to be dirty", strstr(msg, "-dirty") == NULL);

    char want_boot[32];
    snprintf(want_boot, sizeof want_boot, "boot %08lx", (unsigned long)hb_boot_id());
    check("the line carries the boot id this process reads", strstr(msg, want_boot) != NULL);
    check("the line fits the ring's message", strlen(msg) < (size_t)HB_MSG_LEN);

    if (s_fail)
        printf("  line was: %s\n", msg);
    printf("test_boot_line: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
