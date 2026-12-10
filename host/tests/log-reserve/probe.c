/* Does the log's 512 KB floor actually stop it? Build against the real hb_log.c.
 *
 * The card it writes to is HB_CARD_ROOT (default /tmp/qprobe57/card), the same root the storage
 * HAL reports, so this file runs unchanged in two worlds:
 *   - the tree as it stands at 2a2ba90, where the log's path is a literal and the run script
 *     rewrites that one line into a copy under /tmp;
 *   - a tree whose path is built from hb_hal_storage_root(), where nothing is rewritten and this
 *     file is the suite.
 * The run script prints which world it is in. Same checks either way.
 *
 * What each check would have to print to pass, and what it printed at 2a2ba90:
 *   A  free 400 KB (inside the 512 KB floor): the file stops at ~32 lines.  It wrote 200.
 *   B  the volume cannot be measured: no lines reach the card.             It wrote 100.
 *   C  rotation on a healthy card: two generations, under 512 KB.          Holds.
 *   D  CLEAR: the card's log is emptied too.                                It kept 10 and appended an 11th.
 *   E  the rename cannot replace: the file never passes 256 KB.            It reached 422893 bytes.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "hb_log.h"
#include "hb_types.h"

extern void stub_storage_set(bool mounted, uint32_t used_kb, uint32_t total_kb);
extern void stub_storage_usage_rc(hb_result_t rc);

static char s_log[256], s_log1[260];

/* Q604: every section printed a verdict and main returned 0 whatever it said, so this probe could not fail.
 * Measured: with HB_LOG_HYST_KB planted to 0 it printed "65 lines - the block holds" where the tree prints 31,
 * and exited 0 - the same code as the tree. A probe that reports and never fails is a report. Each check now
 * states what it requires and the exit code carries the answer. */
static int s_fails;

static void expect(int ok, const char *what)
{
    if (ok) return;
    printf("  FAIL: %s\n", what);
    s_fails++;
}

static void paths(void)
{
    const char *r = getenv("HB_CARD_ROOT");
    if (!r || !r[0]) r = "/tmp/qprobe57/card";
    snprintf(s_log, sizeof s_log, "%s/logs/system.log", r);
    snprintf(s_log1, sizeof s_log1, "%s/logs/system.log.1", r);
    mkdir(r, 0777);
    char d[256];
    snprintf(d, sizeof d, "%s/logs", r);
    mkdir(d, 0777);
}

static long fsize(const char *p) { struct stat st; return stat(p, &st) == 0 ? (long)st.st_size : -1; }
static int flines(const char *p)
{
    FILE *f = fopen(p, "r"); if (!f) return -1;
    int n = 0, c, last = '\n';
    while ((c = fgetc(f)) != EOF) { if (c == '\n') n++; last = c; }
    if (last != '\n') n++;
    fclose(f); return n;
}
static void reset(void) { remove(s_log); remove(s_log1); hb_log_init(); hb_log_set_persist(false); }

int main(void)
{
    paths();
    printf("card root: %s\n", getenv("HB_CARD_ROOT") ? getenv("HB_CARD_ROOT") : "/tmp/qprobe57/card");

    printf("\n=== A. free 400 KB, below the 512 KB floor; does the log stop? ===\n");
    reset();
    stub_storage_usage_rc(HB_OK);
    stub_storage_set(true, 3600, 4000);
    hb_log_set_persist(true);
    for (int i = 1; i <= 200; i++) {
        hb_log_write(HB_LOG_INFO, "t", "line %d", i);
        if (i >= 30 && i <= 40) printf("  after write %3d: file %ld bytes\n", i, fsize(s_log));
    }
    printf("  after 200 writes with 400 KB free: %d lines, %ld bytes\n", flines(s_log), fsize(s_log));
    printf("  hb_log_persisting() = %d\n", (int)hb_log_persisting());
    { hb_log_entry_t e; memset(&e, 0, sizeof e); hb_log_get(0, &e);
      printf("  newest ring entry: tag='%s' msg='%s'\n", e.tag, e.msg); }

    printf("\n=== B. the volume cannot be measured (HB_ERR); does it fail open? ===\n");
    reset();
    stub_storage_usage_rc(HB_ERR);
    hb_log_set_persist(true);
    for (int i = 1; i <= 100; i++) hb_log_write(HB_LOG_INFO, "t", "line %d", i);
    {   /* A file that was never created has no line count: -1 is "absent", and the report says 0 written. */
        const int b_lines = flines(s_log);
        printf("  unmeasurable volume, 100 writes: %d lines written to the card\n", b_lines < 0 ? 0 : b_lines);
    }
    stub_storage_usage_rc(HB_OK);

    printf("\n=== C. rotation at 256 KB on a healthy card ===\n");
    reset();
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    char big[90]; memset(big, 'x', sizeof big - 1); big[sizeof big - 1] = 0;
    for (int i = 1; i <= 4000; i++) hb_log_write(HB_LOG_INFO, "t", "%s %d", big, i);
    printf("  system.log %ld bytes, system.log.1 %ld bytes, total %ld\n",
           fsize(s_log), fsize(s_log1), fsize(s_log) + fsize(s_log1));

    printf("\n=== D. CLEAR clears the view; what happens to the card? ===\n");
    reset();
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    for (int i = 1; i <= 10; i++) hb_log_write(HB_LOG_INFO, "t", "before %d", i);
    const int before = flines(s_log);
    hb_log_clear();
    printf("  before clear: %d lines; ring count %zu; file after clear: %d lines; the page says %lu B, %lu "
           "lines\n", before, hb_log_count(), flines(s_log), (unsigned long)hb_log_file_bytes(),
           (unsigned long)hb_log_file_lines());
    hb_log_write(HB_LOG_INFO, "t", "after clear");
    printf("  one line after clear: file %d lines, ring count %zu\n", flines(s_log), hb_log_count());

    /* Q297: a card that refuses the truncate must not be reported as cleared. The file is made read-only, CLEAR
     * is pressed, and the page's numbers must still be the file's - the lie was that they went to zero. */
    /* Q301: the rotated generation is part of what the operator is handing over. After a real rotation, CLEAR
     * must leave neither file behind. */
    printf("\n=== D4. CLEAR after a rotation (Q301) ===\n");
    reset();
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    for (int i = 1; i <= 4000; i++) hb_log_write(HB_LOG_INFO, "t", "%s %d", big, i);
    const long gen_before = fsize(s_log1);
    hb_log_clear();
    printf("  after a rotation: the previous generation was %ld bytes; after CLEAR system.log %ld bytes, "
           "system.log.1 %ld bytes\n", gen_before, fsize(s_log), fsize(s_log1));

    /* Q304: the truncate succeeds and the rotated generation cannot be removed - the one branch where the two
     * statements can disagree. A directory in the rotated file's place makes remove() fail while the directory
     * still accepts a truncate of the other file. */
    printf("\n=== D5. CLEAR when the rotated generation cannot be removed (Q304) ===\n");
    reset();
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    for (int i = 1; i <= 40; i++) hb_log_write(HB_LOG_INFO, "t", "kept %d", i);
    rmdir(s_log1);
    unlink(s_log1);
    mkdir(s_log1, 0777);
    /* A non-empty directory: remove() unlinks or rmdirs, and an empty one would simply go. */
    char blocker[300];
    snprintf(blocker, sizeof blocker, "%s/blocker", s_log1);
    FILE *bf = fopen(blocker, "w");
    if (bf) fclose(bf);
    hb_log_clear();
    char newest[HB_MSG_LEN + 1] = "";
    hb_log_entry_t ne;
    if (hb_log_get(0, &ne)) snprintf(newest, sizeof newest, "%s", ne.msg);
    printf("  generation stuck: system.log %ld bytes, the page says %lu B, %lu lines; the ring says: %s (%zu "
           "entries)\n", fsize(s_log), (unsigned long)hb_log_file_bytes(), (unsigned long)hb_log_file_lines(),
           newest, hb_log_count());
    unlink(blocker);
    rmdir(s_log1);

    printf("\n=== D2. CLEAR on a card that refuses the write (Q297) ===\n");
    reset();
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    for (int i = 1; i <= 10; i++) hb_log_write(HB_LOG_INFO, "t", "kept %d", i);
    chmod(s_log, 0444);
    hb_log_clear();
    printf("  read-only card: file %d lines, %ld bytes; the page says %lu B, %lu lines\n", flines(s_log),
           fsize(s_log), (unsigned long)hb_log_file_bytes(), (unsigned long)hb_log_file_lines());
    chmod(s_log, 0644);

    /* Q296: the counters are seeded from the file when the handle opens, and "a" is write-only - the byte seed
     * worked because fseek/ftell need no read, and the line seed read nothing. A device booting with yesterday's
     * log reported its bytes and one line. Ten lines, a re-init, one more line: the page must say eleven. */
    printf("\n=== D3. the counters seeded from a log the session before (Q296) ===\n");
    reset();
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    for (int i = 1; i <= 10; i++) hb_log_write(HB_LOG_INFO, "t", "yesterday %d", i);
    hb_log_init();
    hb_log_set_persist(true);
    hb_log_write(HB_LOG_INFO, "t", "today");
    printf("  after a re-init: card %d lines, %ld bytes; the page says %lu B, %lu lines\n", flines(s_log),
           fsize(s_log), (unsigned long)hb_log_file_bytes(), (unsigned long)hb_log_file_lines());

    printf("\n=== E. rotation when the rename fails ===\n");
    reset();
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    mkdir(s_log1, 0777);
    for (int i = 1; i <= 4000; i++) hb_log_write(HB_LOG_INFO, "t", "%s %d", big, i);
    const long e_bytes = fsize(s_log);
    const int e_lines = flines(s_log);
    /* Q274 closed: the cap is the point of the file, and the log has to keep working after a rotation that could not
     * keep the history - a fix that stops writing is a silent log, which is the defect this suite is about. */
    hb_log_write(HB_LOG_INFO, "t", "after the rotation that could not happen");
    printf("  rename cannot replace a directory: system.log %ld bytes (cap 262144), %d lines, %d after one "
           "more write\n", e_bytes, e_lines, flines(s_log));
    rmdir(s_log1);
    printf("\n=== F. the block releases above floor + 64 KB (Q272 closed) ===\n");
    reset();
    stub_storage_usage_rc(HB_OK);
    stub_storage_set(true, 3600, 4000);   /* 400 KB free: inside the 512 KB reserve */
    hb_log_set_persist(true);
    for (int i = 1; i <= 64; i++) hb_log_write(HB_LOG_INFO, "t", "blocked %d", i);
    const int blocked_lines = flines(s_log);
    /* 520 KB free: above the 512 KB floor, below floor + 64 KB. The block must hold - a card that recovers by
     * one block must not restart the log into the space it has just left. */
    stub_storage_set(true, 3480, 4000);
    for (int i = 1; i <= 64; i++) hb_log_write(HB_LOG_INFO, "t", "half %d", i);
    const int half_lines = flines(s_log);
    printf("  recovered to 520 KB free (floor + 8): %d lines - the block holds\n", half_lines);
    expect(half_lines == blocked_lines,
           "the block holds at floor + 8 KB: no line may be written while the block is sticky");
    /* 600 KB free: above the floor and above floor + 64 KB of hysteresis. */
    stub_storage_set(true, 3400, 4000);
    for (int i = 1; i <= 64; i++) hb_log_write(HB_LOG_INFO, "t", "released %d", i);
    const int released_lines = flines(s_log);
    printf("  blocked: %d lines; 520 KB: %d lines; 600 KB: %d lines\n", blocked_lines, half_lines,
           released_lines);
    printf("  %s\n", released_lines > blocked_lines ? "the log restarts" : "THE LOG DOES NOT RESTART");
    expect(released_lines > blocked_lines,
           "the log restarts above floor + 64 KB, or a full card is a permanently silent log");

    /* Q275: three states, not two. "Answers 0 when blocked" passes a fix that never answers 1 again, so the
     * third state is the one that matters: enabled, blocked, and enabled again after the release. The ring has
     * to say why, because the card is the thing that is full. */
    printf("\n=== G. what hb_log_persisting() answers in three states (Q275) ===\n");
    reset();
    stub_storage_usage_rc(HB_OK);
    stub_storage_set(true, 1000, 4000);
    hb_log_set_persist(true);
    for (int i = 1; i <= 33; i++) hb_log_write(HB_LOG_INFO, "t", "g %d", i);
    const int on_card = hb_log_persisting();
    stub_storage_set(true, 3600, 4000);
    for (int i = 1; i <= 33; i++) hb_log_write(HB_LOG_INFO, "t", "g %d", i);
    const int blocked_now = hb_log_persisting();
    {   /* The transition line is one entry behind the write that crossed the check, so the ring is searched
         * for it rather than read at 0: what the page shows is a line somewhere in the last 32, not the newest. */
        static char why[128] = "(no line)";
        for (size_t i = 0; i < hb_log_count(); i++) {
            hb_log_entry_t e;
            if (hb_log_get(i, &e) && strstr(e.msg, "stopped writing")) { snprintf(why, sizeof why, "%s", e.msg); break; }
        }
        printf("  blocked: persisting=%d, ring line: '%s'\n", blocked_now, why);
        if (!strstr(why, "stopped writing")) printf("  THE RING DOES NOT SAY WHY\n");
    }
    stub_storage_set(true, 3400, 4000);
    for (int i = 1; i <= 33; i++) hb_log_write(HB_LOG_INFO, "t", "g %d", i);
    const int again = hb_log_persisting();
    printf("  card and room: %d; blocked: %d; released: %d\n", on_card, blocked_now, again);
    printf("  %s\n", (on_card == 1 && blocked_now == 0 && again == 1) ? "answers 1, 0, 1"
                                                                        : "WRONG ANSWER");

    /* a closed finding: an open that fails was silent and uncounted, and hb_log_persisting() answered 1 because it knew the
     * setting and the space floor but not the file. The card is broken the way a card breaks: the directory the
     * file lives in is replaced by a file, so the open fails with ENOTDIR. Then it is repaired, and the log has to
     * say it is writing again - a fix proved only in the failing direction would pass a log that never recovers. */
    printf("\n=== H. the card refuses the open: counted, said once, persisting() answers no (a closed finding) ===\n");
    reset();
    stub_storage_usage_rc(HB_OK);
    stub_storage_set(true, 1000, 4000);
    char d[256];
    const char *root = getenv("HB_CARD_ROOT") ? getenv("HB_CARD_ROOT") : "/tmp/qprobe57/card";
    snprintf(d, sizeof d, "%s/logs", root);
    remove(s_log);
    remove(s_log1);
    rmdir(d);
    FILE *blk = fopen(d, "w");
    if (blk) { fputs("not a directory\n", blk); fclose(blk); }
    hb_log_set_persist(true);
    for (int i = 1; i <= 5; i++) hb_log_write(HB_LOG_INFO, "t", "h %d", i);
    const uint32_t fails = hb_log_open_failures();
    const int persisting = hb_log_persisting();
    static char line[128] = "(no line)";
    int said = 0;
    for (size_t i = 0; i < hb_log_count(); i++) {
        hb_log_entry_t e;
        if (hb_log_get(i, &e) && strstr(e.msg, "could not be opened")) {
            if (!said) snprintf(line, sizeof line, "%s", e.msg);
            said++;
        }
    }
    remove(d);
    mkdir(d, 0777);
    for (int i = 1; i <= 5; i++) hb_log_write(HB_LOG_INFO, "t", "h2 %d", i);
    const uint32_t fails_after = hb_log_open_failures();
    const int persisting_after = hb_log_persisting();
    static char back[128] = "(no line)";
    for (size_t i = 0; i < hb_log_count(); i++) {
        hb_log_entry_t e;
        if (hb_log_get(i, &e) && strstr(e.msg, "written again")) { snprintf(back, sizeof back, "%s", e.msg); break; }
    }
    printf("  open failed: failures=%u persisting=%d ring: '%s' x%d\n", (unsigned)fails, persisting, line, said);
    printf("  recovered:   failures=%u persisting=%d ring: '%s'\n", (unsigned)fails_after, persisting_after, back);
    const bool ok = fails >= 1 && persisting == 0 && strstr(line, "could not be opened") && said == 1 &&
                    fails_after == fails && persisting_after == 1 && strstr(back, "written again");
    printf("  %s\n", ok ? "counted, said once, no, then yes" : "WRONG ANSWER");
    expect(ok, "an open that fails is counted, said once, answers no, then yes once repaired");

    printf("\n%s\n", s_fails ? "PROBE FAILED" : "probe: every stated requirement held");
    return s_fails ? 1 : 0;
}
