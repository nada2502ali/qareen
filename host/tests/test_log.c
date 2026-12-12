// deps: ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// The log ring's readers take the lock.
//
// hb_log_write() holds a mutex while it fills a slot and advances the head; the
// readers used to copy out of the ring with no lock at all, so a reader could
// index against a count taken before a wrap, or copy a slot mid-write, or index
// against a count hb_log_clear() had just reset to zero (N3). The mutex is a
// counting stub here, so "did the reader take the lock" is an assertion rather
// than a hope: the take counter must move on every read, and the copy must be the
// entry the ring says it is.
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "hb_log.h"
#include "hb_hal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static int s_pass, s_fail;
static int s_takes, s_gives;
static int s_sem;

SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)&s_sem; }
int xSemaphoreTake(SemaphoreHandle_t s, uint32_t ticks) { (void)s; (void)ticks; s_takes++; return pdTRUE; }
int xSemaphoreGive(SemaphoreHandle_t s) { (void)s; s_gives++; return pdTRUE; }

static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

int main(void)
{
    /* Q821: this suite inherited the card it ran on. On a runner the directory was fresh, so hb_log_init created it,
     * the open that starts persistence pushed its own entry, and three writes left a count of four; on the development
     * box an older log made init take the append path and the ring started empty. The suite now makes the state it
     * assumes - a card with a log file already in it, which is what a device that has run once looks like - instead of
     * finding it on one box and not the other. */
    {
        const char *root = hb_hal_storage_root();
        char dir[128], file[256];
        if (root && root[0]) {
            snprintf(dir, sizeof dir, "%s/logs", root);
            mkdir(root, 0777);
            mkdir(dir, 0777);
            snprintf(file, sizeof file, "%s/system.log", dir);
            FILE *t = fopen(file, "w");
            if (t) fclose(t);
        }
    }
    hb_log_init();
    check("init takes nothing", s_takes == 0, true);

    for (int i = 1; i <= 3; i++) hb_log_write(HB_LOG_INFO, "t", "m%d", i);

    check("a write takes the lock", s_takes == 3 && s_gives == 3, true);

    /* Q817: this suite failed on a CI runner and passed on the development box, and its output said only which checks
     * failed - nothing about what it saw. The snapshot is taken here, after the counter check and before the readers
     * that take the lock themselves, and printed at the end, so a red from this suite answers itself in one line
     * instead of costing another run: the storage root it resolved, the ring's count and newest sequence, the lock
     * counters, and whether persistence is on. */
    const char *diag_root = hb_hal_storage_root();
    const size_t diag_count = hb_log_count();
    hb_log_entry_t diag_newest;
    const bool diag_got = hb_log_get(0, &diag_newest);
    const unsigned diag_seq = diag_got ? (unsigned)diag_newest.seq : 0u;
    const int diag_takes = s_takes, diag_gives = s_gives;

    // A reader must take the lock: this is the defect, stated as a number.
    int before = s_takes;
    const size_t n = hb_log_count();
    check("count takes the lock", s_takes == before + 1, true);
    check("count is 3", n == 3, true);

    hb_log_entry_t e;
    memset(&e, 0, sizeof e);
    before = s_takes;
    check("get returns the newest", hb_log_get(0, &e), true);
    check("get takes the lock", s_takes == before + 1, true);
    check("newest is the last written", strcmp(e.msg, "m3") == 0, true);
    check("seq is the write order", e.seq == 3, true);

    before = s_takes;
    check("get past the end is refused", hb_log_get(3, &e), false);
    check("a refused get still took the lock", s_takes == before + 1, true);
    check("a refused get leaves the buffer alone", strcmp(e.msg, "m3") == 0, true);

    before = s_takes;
    (void)hb_log_dropped();
    check("dropped takes the lock", s_takes == before + 1, true);

    // A full ring drops the oldest and keeps the newest, and the reader sees the
    // same order the writer made.
    for (int i = 4; i <= HB_LOG_RING + 5; i++) hb_log_write(HB_LOG_INFO, "t", "m%d", i);
    check("the ring holds its size", hb_log_count() == HB_LOG_RING, true);
    check("the overflow is counted", hb_log_dropped() == 5, true);
    // The ring holds the newest HB_LOG_RING of the HB_LOG_RING + 5 written, so the
    // oldest still held is the fifth one written.
    char want[16];
    snprintf(want, sizeof want, "m%d", HB_LOG_RING + 5);
    check("newest after the wrap", hb_log_get(0, &e) && strcmp(e.msg, want) == 0, true);
    snprintf(want, sizeof want, "m%d", (HB_LOG_RING + 5) - (HB_LOG_RING - 1));
    check("oldest still held", hb_log_get(HB_LOG_RING - 1, &e) && strcmp(e.msg, want) == 0, true);

    before = s_takes;
    hb_log_clear();
    check("clear takes the lock", s_takes == before + 1, true);
    check("clear empties the ring", hb_log_count() == 0, true);
    check("an emptied ring refuses a read", hb_log_get(0, &e), false);

    printf("test_log: root=%s count=%zu newest=%d seq=%u takes=%d gives=%d persist=%d\n",
           diag_root ? diag_root : "(null)", diag_count, (int)diag_got, diag_seq, diag_takes, diag_gives,
           (int)hb_log_persist_enabled());
    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
