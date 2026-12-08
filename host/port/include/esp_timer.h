#pragma once
#include <stdint.h>
#include <time.h>
/* A frame that renders this machine's uptime cannot be diffed against the last one, and a frame diff is how
 * the one time a tree and a frame disagreed was found. The render build pins the timer the way it pins the
 * clock - the same fixed value the harness declared before Q280 made the state measured - and the suites keep
 * the real one, because there a varying number is what they assert against. */
#ifdef HB_PIN_TIMER
#define HB_PINNED_TIMER_US ((int64_t)4210 * 1000000)
static inline int64_t esp_timer_get_time(void) { return HB_PINNED_TIMER_US; }
#else
static inline int64_t esp_timer_get_time(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}
#endif
