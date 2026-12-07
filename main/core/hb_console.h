#pragma once
// A small console on the UART. Read-only commands answer without a secret; the
// one command that changes the device (clearing the PIN) needs the PIN.
void hb_console_start(void);
