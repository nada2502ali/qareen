#include "hb_reader.h"
#include "hb_board_profile.h"

void hb_reader_map(const hb_input_state_t *st, hb_reader_out_t *out)
{
    if (!out) return;
    out->key = HB_RK_NONE;
    out->ch = 0;
    out->ticks = 0;
    out->pressed = false;
    out->released = false;
    if (!st) return;

    out->ticks = st->ticks;
    out->pressed = st->pressed;
    out->released = st->released_edge;

    switch (st->key) {
    case HB_KEY_NEXT:  out->key = HB_RK_NEXT;  break;
    case HB_KEY_PREV:  out->key = HB_RK_PREV;  break;
    case HB_KEY_PRESS: out->key = HB_RK_ENTER; break;
    case HB_KEY_BACK:  out->key = HB_RK_BACK;  break;
    case HB_KEY_LEFT:  out->key = HB_RK_LEFT;  break;
    case HB_KEY_RIGHT: out->key = HB_RK_RIGHT; break;
    case HB_KEY_CHAR: {
        char c = st->ch;
        /* Shift is a state, not a latch: while it is down the letter under the other finger is the key. The
         * keyboard driver already resolves the shifted character where its own map carries one, and this is the
         * second half of the same rule for the boards whose map carries only the unshifted letter. */
        if (st->shift && c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (c < 0x20 || c == 0x7f) { out->key = HB_RK_NONE; break; }   /* not a character a field can hold */
        out->key = HB_RK_CHAR;
        out->ch = c;
        break;
    }
    case HB_KEY_NONE:
    default:
        out->key = HB_RK_NONE;
        break;
    }
}
