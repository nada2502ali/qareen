#pragma once
#include "hb_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Q400: a task that ended is not a task that crashed. The body cannot report its own result (it is
 * void (*)(void *)), so the exit callback reads the flags it was given: cancel set means somebody
 * asked it to stop, which is a stop and not a crash. Nothing else in the tree can tell the two
 * apart, which is why this exists before the crash counter has a caller. */
struct hb_task_s;
typedef void (*hb_task_exit_fn)(struct hb_task_s *self, void *ctx);

typedef struct hb_task_s {
    char name[16];
    TaskHandle_t handle;
    volatile bool cancel;
    volatile bool running;
    volatile uint8_t progress;   // 0..100, shown in the activity panel
    hb_task_exit_fn on_exit;     // called once, after the body returns
    void *exit_ctx;
} hb_task_t;

void hb_task_set_exit(hb_task_t *t, hb_task_exit_fn cb, void *ctx);

hb_result_t hb_task_start(hb_task_t *t, const char *name, void (*fn)(void *), void *arg,
                          uint32_t stack, int prio);
void hb_task_cancel(hb_task_t *t);
bool hb_task_should_stop(hb_task_t *t);
void hb_task_finish(hb_task_t *t);
