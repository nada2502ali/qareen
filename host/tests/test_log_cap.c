// deps: ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// Q124 closed: the persistent log is on the same volume as the evidence trail, and it had no cap and no
// rotation, so a refused web request (or any repeated warning) could fill the card the records live
// on. hb_log.c keeps HB_LOG_FILE_MAX = 256 KB and rotates: the previous generation is removed, the
// current file is renamed onto <file>.1, and if the rename fails the current generation is truncated
// so the cap holds and the ring says the rotation did not happen.
//
// This suite runs the real writer against a card in /tmp and asserts the cap from the outside: the
// current file never exceeds the cap, a rotation actually leaves a previous generation, and the
// writer is still persisting afterwards. What it cannot reach: a volume where the rename fails, which
// needs a directory in place of the rotated name - the failure branch is asserted in the code's own
// message rather than here.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_log.h"

#define CAP_BYTES (256u * 1024u)

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static long fsize(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 ? (long)st.st_size : -1;
}

/* The file's last line, without its newline. This suite asserted the cap and the rotation for a year and never read a
 * line, which is how a writer that persisted the wrong text under the wrong level stayed green (Q556). */
static bool last_line(const char *p, char *out, size_t cap)
{
    out[0] = 0;
    FILE *f = fopen(p, "r");
    if (!f) return false;
    char line[512];
    bool have = false;
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n) { snprintf(out, cap, "%s", line); have = true; }
    }
    fclose(f);
    return have;
}

int main(void)
{
    const char *root = "/tmp/hb-log-cap";
    char cmd[512], path[256], old[264];
    /* Q579 closed: the card root, and not the logs directory inside it. The setup used to create <root>/logs, and nothing in
     * the firmware ever did: the suite was passing the writer a directory the product does not make, so every open on a
     * device failed and this suite could not see it. The root alone is a mounted volume; the writer makes the rest. */
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(path, sizeof path, "%s/logs/system.log", root);
    snprintf(old, sizeof old, "%s.1", path);

    hb_log_init();
    hb_log_set_persist(true);
    check("the log persists once the card is there", hb_log_persisting());

    /* Two lines, distinct text at distinct levels, then read the file: the last line has to be the second message
     * under the level it was logged at. Red on the code before Q556: the pointer was taken before the push, so the
     * last line carried the first message and the first line was the zeroed slot. */
    HB_LOGI("probe", "first line alpha");
    HB_LOGW("probe", "second line bravo");
    char last[512];
    check("the log file has a line to read", last_line(path, last, sizeof last));
    printf("  last line on the card: %s\n", last);
    check("the last line is the last message logged", strstr(last, "second line bravo") != NULL);
    check("the last line carries the level it was logged at", strstr(last, " W probe second line bravo") != NULL);
    check("the last line is not the message before it", strstr(last, "first line alpha") == NULL);

    for (int i = 0; i < 6000; i++)
        HB_LOGI("cap", "line %d padding padding padding padding padding padding padding", i);

    const long cur = fsize(path), prev = fsize(old);
    printf("  after 6000 lines: current %ld bytes, previous generation %ld bytes\n", cur, prev);
    check("the current generation never exceeds the cap", cur >= 0 && cur <= (long)CAP_BYTES);
    check("a rotation happened: a previous generation exists", prev > 0);
    check("the previous generation is a full one, not a stub", prev > (long)CAP_BYTES / 2);
    check("the writer is still persisting after the rotation", hb_log_persisting());

    /* The second rotation is the one that used to fail: rename onto an existing name is refused on
     * this volume, so the previous generation has to be removed first. Two rotations prove it. */
    for (int i = 0; i < 6000; i++)
        HB_LOGI("cap", "second pass %d padding padding padding padding padding padding", i);
    const long cur2 = fsize(path), prev2 = fsize(old);
    printf("  after a second 6000: current %ld bytes, previous generation %ld bytes\n", cur2, prev2);
    check("the cap still holds after a second rotation", cur2 >= 0 && cur2 <= (long)CAP_BYTES);
    /* The trigger is checked at the top of a write, so a generation can be one entry over the cap
     * before it is rotated. The assertion allows that one entry and refuses anything more. */
    check("the previous generation was replaced, not appended",
          prev2 > 0 && prev2 <= (long)CAP_BYTES + 512);
    check("the cap holds to within one entry", cur2 <= (long)CAP_BYTES + 512);

    printf("log cap: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
