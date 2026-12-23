#pragma once
#include <stddef.h>
#include "hb_sys.h"

/* The /status body, built in one place.
 *
 * N7 added the fifth claim bucket and the total to this object so a client could check that the numbers add up. Both
 * were written and neither was read by anything in the tree: the format lived in hb_web.c, which needs esp_http_server
 * and is not in the host build, so the one object that carries the sum was the one object no test could parse - and
 * the field inventory, which refuses a field with no reader, was right to stop it.
 *
 * The builder is here instead, with no ESP-IDF dependency and with the state passed in rather than fetched, and
 * host/tests/test_web_status.c reads what it produces: five buckets, a total, and the two held to each other.
 *
 * Returns the bytes written, or 0 when the state is missing or the body did not fit - a body that did not fit is not a
 * body, and the handler must not send the truncation. */
size_t hb_web_status_body(char *out, size_t n, const hb_sys_state_t *st, int xfer);
