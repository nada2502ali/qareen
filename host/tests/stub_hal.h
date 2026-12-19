/* The config stub's own surface (stub_hal.c).

 * Q801/Q803 were both a suite calling a function no header declared: legal C, an implicit declaration, and a
 * warning rather than a check - so the strict compile gate named the suite a month after the call was written.
 * The config stub's helpers are a fixture API, not a product one, and they had no header at all: three suites
 * hand-wrote the declarations and a fourth called them with none. This is the one owner.
 */
#ifndef STUB_HAL_H
#define STUB_HAL_H

#include <stdbool.h>

void stub_config_erase(void);
void stub_config_drop_writes(bool on);
void stub_config_drop_writes_for(const char *key);

/* Set to N (1-based) to fail the Nth write and nothing else; 0 to stop failing. */
extern int stub_config_fail_set_i32_at;
extern int stub_config_fail_set_str_at;
void stub_config_fail_set_str_next(void);

#endif
