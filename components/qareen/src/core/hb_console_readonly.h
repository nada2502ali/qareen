#ifndef HB_CONSOLE_READONLY_H
#define HB_CONSOLE_READONLY_H
#include <stdbool.h>
#include "hb_boottrust.h"

/* The console commands that only read. run() calls this where the two matches used to sit, so the
 * order of dispatch is unchanged; the surface facts are passed in rather than duplicated, because
 * hb_console_start() decides them once. */
bool hb_console_readonly(const char *line, bool recovery, hb_boot_state_t boot_state);

#endif
