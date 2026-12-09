#pragma once
#include "hb_types.h"

hb_result_t hb_event_init(void);
hb_result_t hb_event_subscribe(hb_ev_type_t type, hb_ev_cb_t cb, void *ctx);
/* Row 11h, decided 2026-12-09: no caller in the tree. The only subscriber is the UI event callback in hb_ui.c,
 * which subscribes once for the process lifetime and never goes away, so there is nothing to unsubscribe. This
 * exists for a surface that subscribes and is then torn down; when one lands it calls this, and the entry in
 * host/tests/callers-baseline.txt is deleted in the same change. Until then the gate keeps naming it, on purpose. */
void hb_event_unsubscribe(hb_ev_cb_t cb);
hb_result_t hb_event_publish_simple(hb_ev_type_t type, uint32_t a, uint32_t b);
uint32_t hb_event_dropped(void);   // events lost to a full queue, surfaced in the UI
uint32_t hb_event_published(void);
