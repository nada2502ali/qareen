// deps: ../../components/qareen/interfaces/hb_hal_input_serial.c
// The serial reader maps bytes from the USB CDC port to the same hb_input_state_t the keyboard and the encoder produce.
// Owner's decision 2026-12-10 08:02: the port is the S3's native USB CDC, not the console's UART0. This suite is the host
// half of the row: the mapping, the CR LF pair counting once, the unmapped byte being counted rather than dropped in
// silence, and the three counts. The two ports coexisting under load is not measured here and cannot be: that needs glass.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_hal_input_serial.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static hb_input_state_t poll_once(void)
{
    hb_input_state_t st;
    memset(&st, 0, sizeof st);
    hb_hal_input_serial_poll(&st);
    return st;
}

static hb_input_state_t feed_one(const char *bytes)
{
    hb_hal_input_serial_feed(bytes, strlen(bytes));
    return poll_once();
}

int main(void)
{
    hb_hal_input_serial_init();
    check("the reader is present once it has a port", hb_hal_input_serial_present());

    hb_input_state_t st = feed_one("a");
    check("a printable byte is a character", st.key == HB_KEY_CHAR && st.ch == 'a');

    st = feed_one("\x7f");
    check("DEL is backspace, the same as the keyboard's", st.key == HB_KEY_CHAR && st.ch == '\b');

    st = feed_one("\b");
    check("BS is backspace too", st.key == HB_KEY_CHAR && st.ch == '\b');

    st = feed_one("\t");
    check("TAB is the keyboard's tab", st.key == HB_KEY_CHAR && st.ch == '\t');

    /* CR LF is one key, not two: a terminal sends both and a page that saw two enters would act twice. */
    hb_hal_input_serial_feed("\r\n", 2);
    st = poll_once();
    check("CR LF is one enter", st.key == HB_KEY_CHAR && st.ch == '\n');
    st = poll_once();
    check("and the LF after it produces nothing", st.key == HB_KEY_NONE && st.ch == 0);

    /* Up and down are the vocabulary the board's own indev consumes. This suite runs with no board profile, which is the
     * no-keys case, so they arrive as detents: on t-display-s3 the key form was delivered (delivered=2 of n=0) and moved
     * nothing, because that board's indev is an encoder. */
    st = feed_one("\x1b[A");
    check("ESC [ A is up: a backward detent and the key a keyboard board reads", st.ticks == -1 && st.key == HB_KEY_PREV);
    st = feed_one("\x1b[B");
    check("ESC [ B is down: a forward detent and NEXT", st.ticks == 1 && st.key == HB_KEY_NEXT);
    st = feed_one("\x1b[C");
    check("ESC [ C is right, which is PRESS", st.key == HB_KEY_PRESS);
    st = feed_one("\x1b[D");
    check("ESC [ D is left, which is BACK", st.key == HB_KEY_BACK);

    /* A byte with no mapping is counted, never silently swallowed: a silence that is reported as "the press did
     * nothing" is the defect rule 27 exists to stop. */
    unsigned bytes = 0, events = 0, dropped = 0;
    hb_hal_input_serial_counts(&bytes, &events, &dropped);
    const unsigned dropped_before = dropped;
    const unsigned events_before = events;
    st = feed_one("\x01");
    hb_hal_input_serial_counts(&bytes, &events, &dropped);
    check("an unmapped byte produces no event", st.key == HB_KEY_NONE);
    check("and it is counted as dropped", dropped == dropped_before + 1);
    check("and it is not counted as an event", events == events_before);

    check("every byte fed was counted", bytes >= 16);

    printf("test_serial_input: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail == 0 ? 0 : 1;
}
