#pragma once
#include "hb_types.h"
#include <stdbool.h>

// The HTTP surface. Every request needs the device token; the file endpoints are
// additionally gated on the transfer switch, which starts off. A request without
// a valid token is answered 401 and logged, and nothing else happens.
hb_result_t hb_web_start(void);
void hb_web_stop(void);
bool hb_web_running(void);
