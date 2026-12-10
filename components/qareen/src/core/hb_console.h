#pragma once
#include <stdbool.h>
#include <stdint.h>
// A small console on the UART. Read-only commands answer without a secret; the
// one command that changes the device (clearing the PIN) needs the PIN.
void hb_console_start(void);

#ifdef HB_HOST_BUILD
/* Feed the console one line, exactly as the serial task does. Host builds only: see hb_console.c. */
void hb_console_line(const char *line);
/* The proof the last gated console write filled in, so a suite can read the flag the record carries rather
 * than a second copy of the decision (Q373 closed, Q386 closed). Host builds only. */
bool hb_console_last_proved(void);
const char *hb_console_last_proof_value(void);
/* Q587 closed: move the session's last-input stamp into the past, so a suite can reach a lapsed session without
 * waiting five minutes. The device build does not compile it. */
void hb_console_session_age_for_test(uint32_t ms);
#endif

/* Q587 closed: how long a console session lives with no input. The session and presence are two clocks: this one bounds
 * the session, hb_lock_presence_proved() bounds presence, and the tighter one wins - so nobody may read this as
 * what bounds presence. */
#define HB_CONSOLE_SESSION_MS 300000u
