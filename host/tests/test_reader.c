// deps: ../../components/qareen/src/ui/hb_reader.c
/* The reader: what the HAL reports, in the vocabulary a widget understands (Q460 closed).
 *
 * Why this file exists: the HAL filled key, ch and shift and the one caller copied ticks and pressed and dropped
 * the rest. On the cardputer, whose matrix poll returns before the surface poll, ticks is always zero, LVGL fills
 * LV_KEY_ENTER for an encoder indev, and every keystroke arrived as ENTER on the focused widget - focus never
 * moved and no character reached any field. This suite holds the mapping itself: every key the HAL can report,
 * to the key the widget would receive, including the two that decide whether a person can type at all.
 */
#include "hb_reader.h"
#include <stdio.h>
#include <string.h>

static int failures;
static int checks;

static void expect(const char *what, int ok)
{
    checks++;
    if (!ok) { printf("FAIL %s\n", what); failures++; }
}

static hb_reader_out_t map(hb_input_state_t st)
{
    hb_reader_out_t o;
    memset(&o, 0xff, sizeof o);
    hb_reader_map(&st, &o);
    return o;
}

int main(void)
{
    hb_input_state_t st;
    hb_reader_out_t o;

    /* A character is a character: this is the one that was lost, and every field in the product depends on it. */
    memset(&st, 0, sizeof st);
    st.key = HB_KEY_CHAR; st.ch = 'a';
    o = map(st);
    expect("a plain character reaches the widget as itself", o.key == HB_RK_CHAR && o.ch == 'a');

    st.shift = true;
    o = map(st);
    expect("shift makes the letter upper case", o.key == HB_RK_CHAR && o.ch == 'A');

    /* Shift on a character that is not a letter leaves it alone: shift-7 is '&', not 'G'. */
    memset(&st, 0, sizeof st);
    st.key = HB_KEY_CHAR; st.ch = '7'; st.shift = true;
    o = map(st);
    expect("shift on a non-letter changes nothing", o.key == HB_RK_CHAR && o.ch == '7');

    /* A control code is not something a field can hold, and sending one as a key would be a keypress nobody made. */
    memset(&st, 0, sizeof st);
    st.key = HB_KEY_CHAR; st.ch = '\t';
    o = map(st);
    expect("a control code is not a character", o.key == HB_RK_NONE);

    memset(&st, 0, sizeof st); st.key = HB_KEY_NEXT;
    expect("tab moves focus forward", map(st).key == HB_RK_NEXT);
    memset(&st, 0, sizeof st); st.key = HB_KEY_PREV;
    expect("shift-tab moves focus back", map(st).key == HB_RK_PREV);
    memset(&st, 0, sizeof st); st.key = HB_KEY_PRESS;
    expect("enter activates the focused widget", map(st).key == HB_RK_ENTER);
    memset(&st, 0, sizeof st); st.key = HB_KEY_BACK;
    expect("backspace is a key of its own", map(st).key == HB_RK_BACK);

    /* The rotation half is untouched: a wheel or a trackball still reports detents and the press state. */
    memset(&st, 0, sizeof st);
    st.ticks = -2; st.pressed = true;
    o = map(st);
    expect("detents and the press state pass through", o.ticks == -2 && o.pressed && o.key == HB_RK_NONE);

    /* Nothing pressed is nothing sent: a reader that invents a key is a widget that acts on its own. */
    memset(&st, 0, sizeof st);
    o = map(st);
    expect("an idle poll sends nothing", o.key == HB_RK_NONE && o.ticks == 0 && !o.pressed);

    /* The out struct is written on every path, including a null state: a field left as it was found is a
     * stale event, which is the same class as a key that repeats. */
    memset(&o, 0xff, sizeof o);
    hb_reader_map(NULL, &o);
    expect("a null poll still clears the event", o.key == HB_RK_NONE && o.ticks == 0 && !o.pressed);

    if (!failures) printf("test_reader: %d checks, 0 failed\n", checks);
    return failures ? 1 : 0;
}
