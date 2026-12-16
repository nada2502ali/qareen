/* The two ESP-IDF headers the clock needs, implemented for the harness (Q280).
 * The values are fixed, not read from this machine: a frame that renders the machine it runs on
 * cannot be compared with the last one. qshim_pin_time() sets the fixed clock; 14:07 is the value
 * the old stub at stubs.c:70 hard-coded, so the 220 frames keep the time they had. */
#include <stddef.h>
#include <stdio.h>
#include <time.h>
#include "esp_heap_caps.h"
#include "esp_sntp.h"

static size_t s_total = 320u * 1024u, s_free = 180u * 1024u, s_low = 96u * 1024u;
/* The two pools are two pools. This ignored `caps` and answered the same figure for INTERNAL and for SPIRAM, so the
 * monitor page drew "RAM free 180 KB" and "PSRAM free 180 KB" - two rows fed from one number, and a PSRAM figure an S3
 * with megabytes of it does not produce. A frame that shows a state which cannot exist teaches the wrong thing to
 * whoever reads it next, and this frame is the evidence for that page. */
static size_t s_psram_total = 4096u * 1024u, s_psram_free = 3712u * 1024u;
void qshim_set_heap(size_t t, size_t f, size_t l) { s_total = t; s_free = f; s_low = l; }
size_t heap_caps_get_total_size(int caps)
{
    return (caps & MALLOC_CAP_SPIRAM) ? s_psram_total : s_total;
}
size_t heap_caps_get_free_size(int caps)
{
    return (caps & MALLOC_CAP_SPIRAM) ? s_psram_free : s_free;
}
size_t heap_caps_get_minimum_free_size(int caps) { (void)caps; return s_low; }

static int s_sync = SNTP_SYNC_STATUS_RESET;
void esp_sntp_setoperatingmode(int m) { (void)m; }
void esp_sntp_setservername(int i, const char *n) { (void)i; (void)n; }
void esp_sntp_init(void) {}
int sntp_get_sync_status(void) { return s_sync; }
void qshim_set_sync_status(int st) { s_sync = st; }

static time_t s_fake = (time_t)(14 * 3600 + 7 * 60);
void qshim_pin_time(time_t t) { s_fake = t; }
time_t time(time_t *out) { if (out) *out = s_fake; return s_fake; }
