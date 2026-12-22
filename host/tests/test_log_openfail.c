// deps: ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// a closed finding: the log file that could not be opened is silent on the page.
//
// The card is the only place a log survives a reboot, and the failure that made every line vanish - fopen failing -
// had no line, no counter, and no effect on hb_log_persisting(), which answered from the setting and the space floor
// and never asked the file. The Logs page then said "persist: on" over a log writing nothing.
//
// The fix is at 42d82a8 and its proof ran by hand in a scratch copy, which cannot be replayed. This is the replay: the
// file's path is a directory, so every open fails, and the suite asserts what the page says - the word the page draws,
// read from the same function the page draws it from.
//
// A17 adds the case this suite used to name as out of its reach: the stub can make the volume measurement fail, so
// "the page says no room" and "the page cannot measure the volume" are now two assertions and two words.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/stat.h>
#include "hb_log.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* How many lines in the ring mention the text. The ring is what a person reads on the page, so counting it is
 * counting what the page can show. */
static int ring_lines_with(const char *needle)
{
    int n = 0;
    hb_log_entry_t e;
    for (size_t i = 0; i < hb_log_count(); i++) {
        if (!hb_log_get(i, &e)) continue;
        if (strstr(e.msg, needle)) n++;
    }
    return n;
}

int main(void)
{
    const char *root = "/tmp/hb-log-openfail";
    char cmd[512], path[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/logs && mkdir %s/logs/system.log", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    snprintf(path, sizeof path, "%s/logs/system.log", root);
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) { printf("the file's path is not a directory\n"); return 1; }

    setenv("HB_CARD_ROOT", root, 1);
    hb_log_init();
    hb_log_set_persist(true);

    /* One line that wants the card. The open fails, and that is the whole state under test. */
    HB_LOGI("test", "a line that goes nowhere");

    check("the failed open is counted", hb_log_open_failures() >= 1);
    check("persisting is answered by the file, not the setting", hb_log_persisting() == false);
    check("the page says no file", strcmp(hb_log_state_word(), "no file") == 0);
    check("the ring carries the failure once", ring_lines_with("could not be opened") == 1);

    /* Later failures count and do not repeat the line: the ring is what a person reads, and one fact said forty
     * times is a ring with one fact in it. */
    const uint32_t before = hb_log_open_failures();
    HB_LOGI("test", "another line");
    HB_LOGI("test", "and another");
    check("each failed open is counted", hb_log_open_failures() > before);
    check("the ring still carries the failure once", ring_lines_with("could not be opened") == 1);

    /* The recovery path: the file becomes writable, and the ring says so once. */
    if (rmdir(path) != 0) { printf("cannot clear the path %s\n", path); return 1; }
    HB_LOGI("test", "after the repair");
    check("persisting again once the file opens", hb_log_persisting() == true);
    check("the page says on", strcmp(hb_log_state_word(), "on") == 0);
    check("the ring carries the recovery once", ring_lines_with("written again") == 1);
    check("the failure count survives the recovery", hb_log_open_failures() >= 1);

    /* A17: the page's word for a card that stopped taking lines named "no room" for two different facts - a
     * volume it measured and found full, and a volume it could not measure at all. The header of this suite said
     * the unmeasured case was out of its reach; it is in reach now, because the stub can make the measurement
     * fail. A person can act on a full card and can only check the card on an unmeasurable one. */
    {
        extern void stub_storage_usage_rc(hb_result_t rc);
        stub_storage_usage_rc(HB_ERR);
        for (int i = 0; i < 33; i++) HB_LOGI("test", "a line while the volume cannot be measured");
        check("an unmeasurable volume is its own word", strcmp(hb_log_state_word(), "unmeasured") == 0);
        check("and it is not called no room", strcmp(hb_log_state_word(), "no room") != 0);
    }

    printf("test_log_openfail: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
