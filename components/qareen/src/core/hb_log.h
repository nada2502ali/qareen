#pragma once
#include "hb_types.h"

typedef struct {
    uint32_t seq;
    uint32_t ms;
    hb_log_level_t lvl;
    char tag[HB_TAG_LEN];
    char msg[HB_MSG_LEN];
} hb_log_entry_t;

void hb_log_init(void);
void hb_log_write(hb_log_level_t lvl, const char *tag, const char *fmt, ...);
size_t hb_log_count(void);                       // entries currently held
bool hb_log_get(size_t newest_idx, hb_log_entry_t *out);  // 0 = newest
uint32_t hb_log_dropped(void);
void hb_log_set_persist(bool on);                // append to storage when mounted
bool hb_log_persisting(void);                    // writing to the card now: enabled and not blocked
bool hb_log_persist_enabled(void);               // the setting, which the toggle flips
uint32_t hb_log_open_failures(void);             // a closed finding: opens of the log file that failed, counted
/* What the card did, in the words the Logs page uses: off / on / no file / no room.
 * Kept with no caller by the decision of 2026-12-21: the suite reads it (test_log), the page does not - it draws its own
 * word - so this is a function kept alive by its test rather than by a consumer. Named here because the other reading,
 * that a page draws it, was written in docs/PLAN/QUEUE.md and was false; that row is corrected. Either the page adopts it
 * or it goes with its test, and whoever next touches the Logs page decides which. */
const char *hb_log_state_word(void);
void hb_log_clear(void);                         // the ring and the card's file
size_t hb_log_file_bytes(void);                  // what the card holds now, for the page's status line
size_t hb_log_file_lines(void);

#define HB_LOGI(tag, ...) hb_log_write(HB_LOG_INFO, tag, __VA_ARGS__)
#define HB_LOGW(tag, ...) hb_log_write(HB_LOG_WARN, tag, __VA_ARGS__)
#define HB_LOGE(tag, ...) hb_log_write(HB_LOG_ERROR, tag, __VA_ARGS__)
