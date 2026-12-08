// The host's FreeRTOS: a real bounded queue, and tasks that run when the test pumps them.
//
// The queue is an implementation, not a no-op. A stub that accepts and discards makes every test
// above it pass while nothing moves between the two functions, so this one holds the items: a ring
// of fixed-size slots, send refusing when the ring is full, receive refusing when it is empty, and
// the bytes copied in and out.
//
// Tasks are recorded, not run. hb_event_init() starts a dispatcher that loops on a receive, and
// running that body inside xTaskCreate() would spin forever in the harness - a spinning test looks
// like a slow test until it eats the run. So a create records the body and hb_rtos_pump() runs it
// where the test asks, with a bound: a body that never returns is reported as NOT DONE with the
// dispatch count it reached, so the test goes red instead of hanging.
//
// What none of this can show: blocking. There is no scheduler, so portMAX_DELAY cannot be honoured
// and a receive on an empty queue returns instead of waiting. No test may be written as "the
// consumer blocks until the producer sends"; that would measure this choice, not the code.
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#ifndef pdPASS
#define pdPASS 1
#endif
#ifndef pdFALSE
#define pdFALSE 0
#endif

typedef struct {
    uint8_t *buf;
    size_t item, cap, head, count;
} q_t;

QueueHandle_t xQueueCreate(UBaseType_t len, UBaseType_t item_size)
{
    if (len == 0 || item_size == 0) return NULL;
    q_t *q = (q_t *)calloc(1, sizeof *q);
    if (!q) return NULL;
    q->buf = (uint8_t *)calloc((size_t)len, (size_t)item_size);
    if (!q->buf) { free(q); return NULL; }
    q->item = (size_t)item_size;
    q->cap = (size_t)len;
    return (QueueHandle_t)q;
}

void vQueueDelete(QueueHandle_t h)
{
    q_t *q = (q_t *)h;
    if (!q) return;
    free(q->buf);
    free(q);
}

BaseType_t xQueueSend(QueueHandle_t h, const void *item, uint32_t ticks)
{
    (void)ticks;
    q_t *q = (q_t *)h;
    if (!q || !item || q->count == q->cap) return pdFALSE;
    const size_t at = (q->head + q->count) % q->cap;
    memcpy(q->buf + at * q->item, item, q->item);
    q->count++;
    return pdPASS;
}

BaseType_t xQueueReceive(QueueHandle_t h, void *out, uint32_t ticks)
{
    (void)ticks;
    q_t *q = (q_t *)h;
    if (!q || !out || q->count == 0) return pdFALSE;
    memcpy(out, q->buf + q->head * q->item, q->item);
    q->head = (q->head + 1) % q->cap;
    q->count--;
    return pdPASS;
}

UBaseType_t uxQueueMessagesWaiting(QueueHandle_t h)
{
    q_t *q = (q_t *)h;
    return q ? (UBaseType_t)q->count : 0;
}

/* ---- tasks: recorded, then pumped ------------------------------------------------------------ */

#define HB_RTOS_MAX_TASKS 8

static struct {
    TaskFunction_t fn;
    void *arg;
    int state;      /* 0 free, 1 recorded, 2 done */
} s_tasks[HB_RTOS_MAX_TASKS];

BaseType_t xTaskCreate(TaskFunction_t fn, const char *name, uint32_t stack, void *arg,
                       UBaseType_t prio, TaskHandle_t *handle)
{
    (void)name; (void)stack; (void)prio;
    for (int i = 0; i < HB_RTOS_MAX_TASKS; i++) {
        if (s_tasks[i].state == 0) {
            s_tasks[i].fn = fn;
            s_tasks[i].arg = arg;
            s_tasks[i].state = 1;
            if (handle) *handle = (TaskHandle_t)(intptr_t)(i + 1);
            return pdPASS;
        }
    }
    return pdFALSE;
}

void vTaskDelete(TaskHandle_t t) { (void)t; }

void hb_rtos_reset(void)
{
    memset(s_tasks, 0, sizeof s_tasks);
}

hb_rtos_pump_t hb_rtos_pump(unsigned max_dispatches)
{
    hb_rtos_pump_t r = { 0, 0, false };
    for (int i = 0; i < HB_RTOS_MAX_TASKS; i++) {
        if (s_tasks[i].state != 1) continue;
        if (r.dispatches >= max_dispatches) { r.not_done = true; return r; }
        s_tasks[i].state = 2;      /* done before the call: a body that loops is run once, never twice */
        r.dispatches++;
        s_tasks[i].fn(s_tasks[i].arg);
    }
    return r;
}

unsigned hb_rtos_pending(void)
{
    unsigned n = 0;
    for (int i = 0; i < HB_RTOS_MAX_TASKS; i++) if (s_tasks[i].state == 1) n++;
    return n;
}
