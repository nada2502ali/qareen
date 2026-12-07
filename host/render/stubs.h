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

void hb_lock_set_fake(bool on);
