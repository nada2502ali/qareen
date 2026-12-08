#pragma once
// A small console on the UART. Read-only commands answer without a secret; the
// one command that changes the device (clearing the PIN) needs the PIN.
void hb_console_start(void);

#ifdef HB_HOST_BUILD
/* Feed the console one line, exactly as the serial task does. Host builds only: see hb_console.c. */
void hb_console_line(const char *line);
#endif
