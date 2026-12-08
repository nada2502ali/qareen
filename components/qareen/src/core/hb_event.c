#include "hb_event.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

typedef struct { hb_ev_cb_t cb; void *ctx; hb_ev_type_t type; bool used; } sub_t;

static QueueHandle_t s_q;
static sub_t s_subs[HB_MAX_SUBS];
static volatile uint32_t s_dropped, s_published;

static void dispatch_task(void *arg)
{
    hb_event_t ev;
    for (;;) {
        if (xQueueReceive(s_q, &ev, portMAX_DELAY) == pdTRUE) {
            for (int i = 0; i < HB_MAX_SUBS; i++) {
                if (s_subs[i].used && s_subs[i].type == ev.type) {
                    s_subs[i].cb(&ev, s_subs[i].ctx);
                }
            }
        }
    }
}

hb_result_t hb_event_init(void)
{
    s_q = xQueueCreate(32, sizeof(hb_event_t));
    if (!s_q) return HB_ERR_NOMEM;
    memset(s_subs, 0, sizeof(s_subs));
    if (xTaskCreate(dispatch_task, "hb_evt", 3072, NULL, 4, NULL) != pdPASS) return HB_ERR_NOMEM;
    return HB_OK;
}

hb_result_t hb_event_subscribe(hb_ev_type_t type, hb_ev_cb_t cb, void *ctx)
{
    if (!cb) return HB_ERR_ARG;
    for (int i = 0; i < HB_MAX_SUBS; i++) {
        if (!s_subs[i].used) {
            s_subs[i] = (sub_t){ .cb = cb, .ctx = ctx, .type = type, .used = true };
            return HB_OK;
        }
    }
    return HB_ERR_NOMEM;
}

void hb_event_unsubscribe(hb_ev_cb_t cb)
{
    for (int i = 0; i < HB_MAX_SUBS; i++)
        if (s_subs[i].used && s_subs[i].cb == cb) s_subs[i].used = false;
}

/* 11i: called only from hb_event_publish_simple() below. The public surface is the wrapper; the
 * full event never leaves this file, so it does not get a header declaration. */
static hb_result_t publish_full(const hb_event_t *ev)
{
    if (!ev || !s_q) return HB_ERR_STATE;
    s_published++;
    if (xQueueSend(s_q, ev, 0) != pdTRUE) { s_dropped++; return HB_ERR_BUSY; }
    return HB_OK;
}

hb_result_t hb_event_publish_simple(hb_ev_type_t type, uint32_t a, uint32_t b)
{
    hb_event_t ev = { .type = type, .a = a, .b = b };
    return publish_full(&ev);
}

uint32_t hb_event_dropped(void) { return s_dropped; }
uint32_t hb_event_published(void) { return s_published; }
