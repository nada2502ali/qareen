#include "hb_log.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_timer.h"

static hb_log_entry_t s_ring[HB_LOG_RING];
static size_t s_head, s_count;
static uint32_t s_seq, s_dropped;
static bool s_persist;
static SemaphoreHandle_t s_lock;
static FILE *s_file;

void hb_log_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    memset(s_ring, 0, sizeof(s_ring));
    s_head = s_count = 0;
    s_seq = s_dropped = 0;
    s_persist = false;
    s_file = NULL;
}

void hb_log_set_persist(bool on)
{
    if (xSemaphoreTake(s_lock, portMAX_DELAY) != pdTRUE) return;
    s_persist = on;
    if (!on && s_file) { fclose(s_file); s_file = NULL; }
    xSemaphoreGive(s_lock);
}

bool hb_log_persisting(void) { return s_persist; }

void hb_log_write(hb_log_level_t lvl, const char *tag, const char *fmt, ...)
{
    if (!s_lock) return;
    char buf[HB_MSG_LEN];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(20)) != pdTRUE) { s_dropped++; return; }
    hb_log_entry_t *e = &s_ring[s_head];
    e->seq = ++s_seq;
    e->ms = (uint32_t)(esp_timer_get_time() / 1000);
    e->lvl = lvl;
    snprintf(e->tag, sizeof(e->tag), "%s", tag ? tag : "hb");
    snprintf(e->msg, sizeof(e->msg), "%s", buf);
    s_head = (s_head + 1) % HB_LOG_RING;
    if (s_count < HB_LOG_RING) s_count++; else s_dropped++;

    if (s_persist) {
        if (!s_file) s_file = fopen("/storage/logs/system.log", "a");
        if (s_file) {
            static const char *L[] = { "D", "I", "W", "E" };
            fprintf(s_file, "%lu %s %s %s\n", (unsigned long)e->ms, L[lvl & 3], e->tag, e->msg);
            fflush(s_file);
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
    xSemaphoreGive(s_lock);
}
