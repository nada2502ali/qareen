#include "hb_log.h"
#include "hb_config.h"
#include "hb_hal.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_timer.h"

static hb_log_entry_t s_ring[HB_LOG_RING];
static size_t s_head, s_count;
static uint32_t s_seq, s_dropped;
static bool s_persist;

/* The persistent log is on the same volume as the evidence trail, and it had no cap and no
 * rotation: anything that can make the device log could fill the card, and the first thing
 * to fail would be the function the device exists for (Q124 closed). One generation of history is
 * enough to debug with, and the ceiling is small enough that it can never matter. */
/* Q277 closed: the path was a literal, so nothing that ran on a host could create it - which is why five defects on the
 * file that guards the record's space survived: no test could reach the file. Built from the storage root the
 * HAL reports, the way the evidence writer builds its paths, so a probe can point a card at a directory and the
 * same source runs. */
static char s_log_file[192];
static char s_log_file1[200];
#define HB_LOG_FILE      s_log_file
#define HB_LOG_FILE_OLD  s_log_file1
#define HB_LOG_FILE_MAX  (256u * 1024u)
/* Below this much free space the log stops writing to the card. The evidence chain is the
 * device's core function and the log is not: on a volume with one free cluster the log
 * would take it, the artifact write would come up short, and every failure path logs
 * another line - a loop that starves the record it is describing (Q125). */
#define HB_LOG_MIN_FREE_KB 512u
/* Q272 closed: the log restarts only when the volume is above the floor by this much. A card that recovers by one
 * block must not start writing into the space it has just left. */
#define HB_LOG_HYST_KB 64u
static size_t s_file_bytes;
/* a closed finding: the open's own state. s_open_failed is whether the last attempt failed, so the ring says it once when it
 * starts failing and once when it recovers; s_open_failures is the count the Logs page shows. */
static bool s_open_failed;
static uint32_t s_open_failures;
/* Q276: the card's line count, tracked rather than re-read: the Logs page shows it, and a page that counts a
 * 256 KB file on every refresh is a page that blocks the writer for a number it already has. Seeded from the file
 * when the handle is opened, so a log from the session before is counted too. */
static size_t s_file_lines;
static FILE *s_file;
/* Q272 closed: the volume is inside the evidence reserve. A flag, consulted before the file is opened, because the
 * stop used to be a closed handle that the next write reopened. */
static bool s_blocked;
/* A17: why the log stopped writing to the card. The page's word answered "no room" for two different facts - a
 * volume it measured and found full, and a volume it could not measure at all - and a person can act on the
 * first and can only check the card on the second. */
static int s_blocked_why;   /* 0 none, 1 unmeasurable, 2 no room */

/* Declared before the rotation, which is the first caller: the rotation runs under s_lock, so it pushes the ring
 * through the lockless path rather than through hb_log_write() (Q275). */
/* Q556: it answers with the entry it filled. The caller used to compute the slot itself, from the same
 * "last written" arithmetic, and the two copies disagreed: the pointer was taken before the push, so every
 * persisted line carried the previous message under the current level, the first line was the zeroed slot and
 * the line before a stop was never written. One answer, from the function that fills the slot. */
static hb_log_entry_t *ring_push_locked(hb_log_level_t lvl, const char *tag, const char *msg);

static void log_rotate_if_needed(void)
{
    if (s_file_bytes < HB_LOG_FILE_MAX || !s_file) return;
    fclose(s_file);
    s_file = NULL;
    /* Q274 closed: the rename was unchecked, and on the volume this device actually uses a rename onto an existing
     * name fails - so the second rotation onward never happened, the handle reopened in append mode onto a
     * full file, and the cap the file exists to keep was gone: 422893 bytes against 262144. The previous
     * generation is removed first, which is what makes the rename legal there, and the result is checked.
     * If the file still cannot be moved aside, the cap wins over the history: the current generation is
     * truncated, because one generation of debugging is worth less than the record's space, and the ring says
     * so rather than leaving a rotation that quietly did not happen. */
    remove(HB_LOG_FILE_OLD);
    if (rename(HB_LOG_FILE, HB_LOG_FILE_OLD) != 0) {
        FILE *t = fopen(HB_LOG_FILE, "w");
        if (t) fclose(t);
        /* The caller holds s_lock, so this is the push without it (Q275). */
        ring_push_locked(HB_LOG_WARN, "log",
                         "the log could not be rotated: the oldest generation is dropped, the cap holds");
    }
    s_file_bytes = 0;
}
static SemaphoreHandle_t s_lock;

/* Q275: the ring push, without the lock. hb_log_write() takes s_lock and the block transitions happen inside
 * it, so a transition that logged through the public path would deadlock on its own mutex. One push, two
 * callers, and the lock stays where it is. */
static hb_log_entry_t *ring_push_locked(hb_log_level_t lvl, const char *tag, const char *msg)
{
    hb_log_entry_t *e = &s_ring[s_head];
    e->seq = ++s_seq;
    e->ms = (uint32_t)(esp_timer_get_time() / 1000);
    e->lvl = lvl;
    snprintf(e->tag, sizeof(e->tag), "%s", tag ? tag : "hb");
    snprintf(e->msg, sizeof(e->msg), "%s", msg);
    s_head = (s_head + 1) % HB_LOG_RING;
    if (s_count < HB_LOG_RING) s_count++; else s_dropped++;
    return e;
}

void hb_log_init(void)
{
    /* Q708: init is where the path is named, so it is where the directory that holds it is made. The writer makes it on
     * every attempt too (Q579), but a clear that arrives before the first write opened "w" under a directory that did not
     * exist yet, so the first frame of a run truncated nothing and said it had. */
    {
        const char *root = hb_hal_storage_root();
        char dir[192];
        snprintf(dir, sizeof dir, "%s/logs", root);
        mkdir(dir, 0777);
    }
    snprintf(s_log_file, sizeof s_log_file, "%s/logs/system.log", hb_hal_storage_root());
    snprintf(s_log_file1, sizeof s_log_file1, "%s.1", s_log_file);
    s_lock = xSemaphoreCreateMutex();
    memset(s_ring, 0, sizeof(s_ring));
    s_head = s_count = 0;
    s_seq = s_dropped = 0;
    /* Q577: persistence is on unless the operator turned it off, and the switch is remembered. A log that started
     * off, forgot the switch every reboot and kept twenty minutes in RAM that died with the power contradicted the
     * product's one claim - that it records what happened and can show it later. A default that loses evidence is not
     * a preference with a setting in front of it. */
    s_persist = hb_config_get_i32("log_persist", 1) != 0;
    s_blocked = false;
    s_blocked_why = 0;   /* a fresh init is a fresh state: the flag survived a re-init and the next section
                          * started blocked for a reason that belonged to the section before it */
    /* Q557: the same rule as the line above, applied to the rest of the state it names. These four survived a
     * re-init: a failed open from the section before made the next section start "the log file could not be
     * opened" and answer persisting() no, and the byte and line counters started from the previous section's
     * totals. The reserve probe calls init per case, so every case after the first read the first one's numbers. */
    s_open_failed = false;
    s_open_failures = 0;
    s_file_bytes = 0;
    s_file_lines = 0;
    s_file = NULL;
}

void hb_log_set_persist(bool on)
{
    if (xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return;
    s_persist = on;
    /* Q577: the switch survives the boot that follows it. Its result is not swallowed: a store that will not take
     * the setting is a log that will come back on next boot, and the page reads the setting it just set. */
    (void)hb_config_set_i32("log_persist", on ? 1 : 0);
    if (!on && s_file) { fclose(s_file); s_file = NULL; }
    xSemaphoreGive(s_lock);
}

/* Q275: the truth, not the setting. A log that has stopped writing to the card because the volume is inside the
 * evidence reserve is not persisting, and answering 1 there told the Logs page "on" while 200 lines went nowhere.
 * hb_log_persist_enabled() is the setting, for the toggle: the two are different questions and the page asks
 * both. */
bool hb_log_persisting(void)
{
    if (!s_lock) return false;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) return false;
    /* a closed finding: "on" is answered by the card, not by the button. A setting that is on, space that is free and no
     * handle is a log writing nowhere, and this used to say it was persisting. */
    const bool on = s_persist && !s_blocked && !s_open_failed;
    xSemaphoreGive(s_lock);
    return on;
}

bool hb_log_persist_enabled(void) { return s_persist; }

uint32_t hb_log_open_failures(void)
{
    if (!s_lock) return s_open_failures;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) return s_open_failures;
    const uint32_t n = s_open_failures;
    xSemaphoreGive(s_lock);
    return n;
}

/* a closed finding: the page's word for the card's state, in one place. It was an if-chain inside the Logs page, so the only
 * thing that could check it was a frame, and a frame is a reading. The page calls this now, and so does the suite
 * that makes the file unopenable - the instrument sees the string the page draws rather than one that resembles it. */
const char *hb_log_state_word(void)
{
    if (!hb_log_persist_enabled()) return "off";
    if (hb_log_persisting()) return "on";
    /* A17: the two reasons a card stops taking lines are two words, because they ask the person for two
     * different things - one is a full card, the other is a card the device cannot measure. They are read
     * before the open-failure count, because that count is history: a file that failed to open once and opens
     * now would otherwise mask why the log is stopped today. */
    if (s_blocked_why == 1) return "unmeasured";
    if (s_blocked_why == 2) return "no room";
    if (hb_log_open_failures()) return "no file";
    return "no room";
}

void hb_log_write(hb_log_level_t lvl, const char *tag, const char *fmt, ...)
{
    if (!s_lock) return;
    char buf[HB_MSG_LEN];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) { s_dropped++; return; }
    hb_log_entry_t *e = ring_push_locked(lvl, tag, buf);   /* the entry the push filled, from the push */

    if (s_persist) {
        /* Q272 closed: the floor was checked only while a handle was open, and the stop was not sticky - the next
         * write reopened the file. Measured with 400 KB free, already inside the reserve: 200 writes put 200
         * lines on the card and hb_log_persisting() still said 1. The measurement happens whether or not a
         * handle is open, so a stopped log can recover; the refusal is a flag consulted before opening; and it
         * clears only above the floor plus hysteresis. */
        if ((s_seq & 31u) == 0) {
            uint32_t used_kb = 0, total_kb = 0;
            const hb_result_t ur = hb_hal_storage_usage(&used_kb, &total_kb);
            if (ur != HB_OK || total_kb <= used_kb) {
                /* Q273: a volume that cannot be measured is not a volume with room. The check used to fall
                 * through this branch and leave the log writing, so a card whose free space the HAL could not
                 * report got 100 lines written into the evidence reserve - the one failure the floor exists to
                 * prevent, reached by the failure of the measurement rather than by a full card. It clears the
                 * same way every other block does: the next measurement that answers and finds room above the
                 * floor plus hysteresis. */
                if (!s_blocked) {
                    s_blocked = true;
                    s_blocked_why = 1;
                    ring_push_locked(HB_LOG_WARN, "log",
                                     ur != HB_OK ? "the volume cannot be measured: the log stopped writing to the card"
                                                 : "no free space reported: the log stopped writing to the card");
                }
            } else {
                const uint32_t free_kb = total_kb - used_kb;
                /* Q275: a transition that happens on the glass and says nothing is the state a reader cannot
                 * act on. The ring is where the page reads; the card may be exactly what is full. */
                if (!s_blocked && free_kb < HB_LOG_MIN_FREE_KB) {
                    s_blocked = true;
                    s_blocked_why = 2;
                    ring_push_locked(HB_LOG_WARN, "log",
                                     "storage under 512 KB free: the log stopped writing to the card");
                } else if (s_blocked && free_kb >= HB_LOG_MIN_FREE_KB + HB_LOG_HYST_KB) {
                    s_blocked = false;
                    s_blocked_why = 0;
                    ring_push_locked(HB_LOG_INFO, "log",
                                     "storage above 576 KB free: the log is writing to the card again");
                }
            }
            if (s_blocked && s_file) {
                fclose(s_file);
                s_file = NULL;
                s_file_bytes = 0;
                s_dropped++;
            }
        }
        if (!s_blocked) {
            /* Q708: the path is empty until hb_log_init names it, and a write that arrives before that tried to open "" -
             * which failed, pushed "the log file could not be opened" into the ring, and left a line with tag "log" that no
             * frame is allowed to draw. The page whose subject was a refusal then drew nothing, and three gates read that as
             * a page failure. Before the path is named there is no file to open and nothing is lost: init opens it. */
            if (!s_file && HB_LOG_FILE[0] != 0) {
                /* Q296: "a" is write-only, and the seeding below reads the file to count its lines - fgetc failed
                 * at once and the line count seeded to 0, so a device booting with yesterday's log reported its
                 * bytes and a handful of lines. The pair looked plausible, which is why it survived. "a+" reads.
                 * The caveat: the seed now reads up to 256 KB inside s_lock on the first write after an open, and
                 * that is unmeasured on a device - it is bounded by the file's own cap, and it is a cost named
                 * rather than a cost denied. */
                /* Q579 closed: the file lives in <root>/logs, and nothing in the tree ever created that directory - the
                 * device's own suite did it with `mkdir -p $root/logs`, so the writer was tested against a directory
                 * the product does not make. Every open on a real volume failed, the ring said "the log file could
                 * not be opened", and the persistence that is on by default wrote nothing anywhere. The writer makes
                 * its own directory now, every attempt, so a volume mounted after boot gets one too. A root that
                 * refuses the mkdir leaves the open to fail as before, with the same line. */
                char dir[200];
                snprintf(dir, sizeof dir, "%s", HB_LOG_FILE);
                char *slash = strrchr(dir, '/');
                if (slash != NULL) { *slash = 0; mkdir(dir, 0777); }
                s_file = fopen(HB_LOG_FILE, "a+");
                if (!s_file) {
                    /* a closed finding: a failed open said nothing at all - no ring line, no count - and hb_log_persisting()
                     * answered 1 because it knew about the setting and the space floor but not about the file.
                     * The Logs page read "persist: on" while every line went nowhere. The failure is counted, the
                     * first one is said once, and persisting() answers no until a handle exists. */
                    s_open_failures++;
                    if (!s_open_failed) {
                        s_open_failed = true;
                        ring_push_locked(HB_LOG_WARN, "log",
                                         "the log file could not be opened: nothing is written to the volume");
                    }
                } else if (s_open_failed) {
                    s_open_failed = false;
                    ring_push_locked(HB_LOG_INFO, "log", "the log file opened: the card is written again");
                }
                if (s_file) {   // seed the counters with what is already there
                    if (fseek(s_file, 0, SEEK_END) == 0) {
                        const long at = ftell(s_file);
                        s_file_bytes = at > 0 ? (size_t)at : 0;
                    }
                    if (fseek(s_file, 0, SEEK_SET) == 0) {
                        size_t lines = 0;
                        int c;
                        while ((c = fgetc(s_file)) != EOF) {
                            if (c == '\n') lines++;
                        }
                        s_file_lines = lines;
                    }
                }
            }
            if (s_file) {
                static const char *L[] = { "D", "I", "W", "E" };
                const int w = fprintf(s_file, "%lu %s %s %s\n", (unsigned long)e->ms, L[lvl & 3], e->tag,
                                      e->msg);
                fflush(s_file);
                if (w > 0) {
                    s_file_bytes += (size_t)w;
                    /* One line per write, unless the message carried its own newlines. */
                    s_file_lines++;
                    for (const char *c = e->msg; *c; c++) if (*c == '\n') s_file_lines++;
                }
                log_rotate_if_needed();
            }
        }
    }
    xSemaphoreGive(s_lock);
}

/* The writers hold s_lock; these three did not. A reader could index against a
 * count taken before a wrap, copy a slot while hb_log_write() was filling it, and
 * hand back a half-written tag and message - and hb_log_clear() took the lock, so
 * a reader could index against a count that had just been reset to zero. The
 * readers take the lock and copy inside it (N3). */
size_t hb_log_count(void)
{
    if (!s_lock || xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) return 0;
    const size_t n = s_count;
    xSemaphoreGive(s_lock);
    return n;
}

bool hb_log_get(size_t newest_idx, hb_log_entry_t *out)
{
    if (!out) return false;
    if (!s_lock || xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) return false;
    bool ok = false;
    if (newest_idx < s_count) {
        const size_t idx = (s_head + HB_LOG_RING - 1 - newest_idx) % HB_LOG_RING;
        *out = s_ring[idx];
        ok = true;
    }
    xSemaphoreGive(s_lock);
    return ok;
}

uint32_t hb_log_dropped(void)
{
    if (!s_lock || xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) return 0;
    const uint32_t d = s_dropped;
    xSemaphoreGive(s_lock);
    return d;
}

void hb_log_clear(void)
{
    if (!s_lock || xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return;
    s_head = s_count = 0;
    /* Q276: CLEAR emptied the ring and left the card's file alone, so the page said cleared while every line was
     * still on the card and the next line was appended to them - the button meant "clear the view" and looked
     * like it meant "clear the record". It clears both. */
    if (s_file) {
        fclose(s_file);
        s_file = NULL;
    }
    /* Q297: the truncate was unchecked and the counters were zeroed either way, so on a card that refused the
     * write the file kept every line and the page said cleared - the same lie as Q276, one branch further in. The
     * counters are only zeroed when the file was actually emptied, and the ring says so when it was not. */
    FILE *t = fopen(HB_LOG_FILE, "w");
    bool old_gone = true;
    if (t) {
        fclose(t);
        /* Q301: the rotated generation is the record too. CLEAR truncated system.log and left system.log.1 at the
         * full cap while the page said 0 B, 0 lines - Q276 one file over, and the number that would have shown it
         * is the one Q276 added. Both generations go, and the counters are only zeroed when both are gone. */
        old_gone = (remove(HB_LOG_FILE_OLD) == 0);
        if (!old_gone) {
            FILE *r = fopen(HB_LOG_FILE_OLD, "r");
            if (!r) old_gone = true;   /* there was no generation to remove */
            else fclose(r);
        }
    }
    if (t) {
        /* Q304: the truncate succeeded, so the counters describe a file that is now empty and they go to zero -
         * they used to be kept when the generation could not be removed, which made them describe bytes that were
         * already gone. And the line names the file that still holds the lines, because the old one named the file
         * that is empty: an operator reading it opened system.log, found nothing, and stopped believing the log. */
        s_file_bytes = 0;
        s_file_lines = 0;
        if (!old_gone) {
            ring_push_locked(HB_LOG_WARN, "log",
                             "the log's file is empty; the rotated generation could not be removed and still "
                             "holds its lines");
        }
    } else if (s_file_bytes > 0) {
        /* Only when there was something to clear: a frame that logs a refusal to empty an empty file is a frame
         * that produces a log line for nothing, and the harness fails those by design. */
        ring_push_locked(HB_LOG_WARN, "log",
                         "the card refused to clear: the log's file still holds its lines");
    }
    xSemaphoreGive(s_lock);
}

size_t hb_log_file_bytes(void)
{
    if (!s_lock || xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) return 0;
    const size_t v = s_file_bytes;
    xSemaphoreGive(s_lock);
    return v;
}

size_t hb_log_file_lines(void)
{
    if (!s_lock || xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) return 0;
    const size_t v = s_file_lines;
    xSemaphoreGive(s_lock);
    return v;
}
