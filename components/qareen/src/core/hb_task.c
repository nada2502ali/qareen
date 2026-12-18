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
    /* Q401 closed: hb_task_finish() had no caller while this function cleared the same two fields by hand,
     * so the one function that says "this task is over" was the one nothing called. The row's verdict
     * asked for the loop to poll the cancel flag - app_wifi's stop predicate does, and test_scanwin
     * walks it - and for the task to be finished through the accessor rather than around it.
     *
     * The 18 Dec audit, item 8: this ran after the exit callback, so when the callback fired the task still
     * read as running. hb_app_note_crash() restarts the app from that callback, the restart's start hook asks
     * for a task, and hb_task_start refused it because this one had not finished - so the documented
     * "restart once" could not restart an app that owns a task, which is every radio app. Finished first: the
     * flag is down before anybody is told, and a restart from the callback gets a clean start.
     *
     * That order fixes a second fault the audit did not name, and the two are worth telling apart because a
     * fix that only made the restart succeed would leave this one standing: a callback that starts a new task
     * on the same hb_task_t would have had the new task's running flag cleared by THIS task's finish on the
     * way out, so the app would be running with a worker the manager believed had ended. Nothing may clear
     * the flag after the callback has run. */
    hb_task_finish(t.owner);
    if (t.owner->on_exit) t.owner->on_exit(t.owner, t.owner->exit_ctx);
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
