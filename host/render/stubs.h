// The harness's own stand-ins, and nothing else.
//
// These functions exist only in the host build: they replace a service that needs
// FreeRTOS, a radio or a keypad. They are declared here rather than in a module
// header on purpose, so no reader of components/ can think the firmware exports
// hb_lock_set_fake. Calling one without this declaration made the renderer call
// it through an implicit int return, which is a guess about the prototype at
// every call site.
#pragma once

#include <stdbool.h>
#include <stddef.h>

void hb_lock_set_fake(bool on);
void hb_netmgr_set_fake_ap(bool on, const char *token);

/* Q212 closed: the settable inputs a scene uses instead of the harness answering with a constant. */
#include "hb_types.h"
void stub_evidence_set_count(size_t n);
void stub_evidence_set_write_result(hb_result_t r);
void stub_evidence_set_digest(const char *hex);
void stub_task_set_start_result(hb_result_t r);

/* The module build's input (sim/): the same keys the environment's typing sends, arriving at runtime instead.
 * A page in a browser has no environment to set per press, and a second input path written for it would prove
 * something about the second path rather than about the board's reader. */
void hb_stub_rt_on(void);
void hb_stub_rt_key(char c);
void hb_stub_rt_press(bool down);
void hb_stub_rt_hold(int ms);
void hb_stub_rt_user_key(bool down);
