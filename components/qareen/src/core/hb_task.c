#include "hb_task.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { hb_task_t *owner; void (*fn)(void *); void *arg; } tramp_t;

static void task_entry(void *p)
{
    tramp_t t = *(tramp_t *)p;
    free(p);
    t.fn(t.arg);
    /* Before the task goes, after the body: the one moment where the flags still say whether this
     * ended because it was asked to or because something went wrong. */
    if (t.owner->on_exit) t.owner->on_exit(t.owner, t.owner->exit_ctx);
    /* Q401 closed: hb_task_finish() had no caller while this function cleared the same two fields by hand,
     * so the one function that says "this task is over" was the one nothing called. The row's verdict
     * asked for the loop to poll the cancel flag - app_wifi's stop predicate does, and test_scanwin
     * walks it - and for the task to be finished through the accessor rather than around it. */
    hb_task_finish(t.owner);
    vTaskDelete(NULL);
}

hb_result_t hb_task_start(hb_task_t *t, const char *name, void (*fn)(void *), void *arg,
                          uint32_t stack, int prio)
{
    if (!t || !fn || t->running) return HB_ERR_STATE;
    tramp_t *tr = malloc(sizeof(*tr));
    if (!tr) return HB_ERR_NOMEM;
    *tr = (tramp_t){ t, fn, arg };
    memset(t->name, 0, sizeof(t->name));
    snprintf(t->name, sizeof(t->name), "%s", name ? name : "task");
    t->cancel = false;
    t->progress = 0;
    /* The flag goes up before the task exists. xTaskCreate may run the new task on
     * the other core before this function returns, and a job that finishes in that
     * window cleared the flag that this line then set again: the task read as
     * running for the life of the device and the app refused to start another
     * (Q12). A failed create puts the flag back. */
    t->running = true;
    if (xTaskCreate(task_entry, t->name, stack, tr, prio, &t->handle) != pdPASS) {
        t->running = false;
        free(tr);
        return HB_ERR_NOMEM;
    }
    return HB_OK;
}

void hb_task_set_exit(hb_task_t *t, hb_task_exit_fn cb, void *ctx)
{
    if (!t) return;
    t->on_exit = cb;
    t->exit_ctx = ctx;
}

void hb_task_cancel(hb_task_t *t) { if (t) t->cancel = true; }
bool hb_task_should_stop(hb_task_t *t) { return t && t->cancel; }
void hb_task_finish(hb_task_t *t) { if (t) { t->running = false; t->progress = 100; } }
