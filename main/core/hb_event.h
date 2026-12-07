#pragma once
#include "hb_types.h"

hb_result_t hb_event_init(void);
hb_result_t hb_event_subscribe(hb_ev_type_t type, hb_ev_cb_t cb, void *ctx);
void hb_event_unsubscribe(hb_ev_cb_t cb);
hb_result_t hb_event_publish(const hb_event_t *ev);
hb_result_t hb_event_publish_simple(hb_ev_type_t type, uint32_t a, uint32_t b);
uint32_t hb_event_dropped(void);   // events lost to a full queue, surfaced in the UI
uint32_t hb_event_published(void);
