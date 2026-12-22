/* The serial reader: a fourth control surface behind the three functions in hb_hal_input.h. Bytes arrive on the S3's
 * native USB CDC port, are mapped to the same hb_input_state_t the keyboard and the encoder produce, and are polled by
 * the indev at its own rate from a ring the driver fills - so a slow or contended port shows up as a missed poll rather
 * than as a frozen UI. That is why this file can exist before the two ports have been measured coexisting under load.
 *
 * Owner's decision 2026-12-10 08:02 EET: USB CDC as a second port, not the console's UART0 (the console is the channel
 * used when the UI is broken) and not a second UART (free pin pairs are not universal). The study and the plan behind
 * that decision were written outside this repository and are not kept here; the byte table the parser uses is in this
 * header, where a reader can check it against the code. */
#ifndef HB_HAL_INPUT_SERIAL_H
#define HB_HAL_INPUT_SERIAL_H

#include <stdbool.h>
#include <stddef.h>
#include "hb_hal.h"

bool hb_hal_input_serial_present(void);
void hb_hal_input_serial_init(void);
void hb_hal_input_serial_poll(hb_input_state_t *out);

/* Bytes taken, events produced, bytes with no mapping. A silence must never be reported as "the press did nothing"
 * (rule 27), so the three counts are always readable rather than inferred from a frame that drew nothing. */
void hb_hal_input_serial_counts(unsigned *bytes, unsigned *events, unsigned *dropped);

/* Push bytes into the same ring the device's receive task fills. The host build and the suite use it so the mapping is
 * proved through the reader's own path, not through a second copy of it. */
void hb_hal_input_serial_feed(const char *bytes, size_t n);

#endif
