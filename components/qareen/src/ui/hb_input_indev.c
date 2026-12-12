#include "hb_input_indev.h"
#include "hb_hal_input_serial.h"
#include "hb_reader.h"
#include "hb_board_profile.h"
#include "hb_hal.h"
#include "hb_hold.h"
#include <stdlib.h>
#include "hb_lock.h"
#include "hb_apps.h"
#include "hb_ui.h"

/* Q460 closed: what the reader said, in the two kinds of indev LVGL has for it.
 *
 * The reader used to copy ticks and pressed and drop key, ch and shift. On a board with keys that meant every
 * keystroke arrived as a press on the focused widget - LVGL fills LV_KEY_ENTER for an encoder indev and zeroes
 * enc_diff while pressed - so focus never moved and no character reached any field: the launcher was stuck on its
 * first focusable row and the terminal could not be typed into.
 *
 * One poll per LVGL tick, cached, because two indevs read the same tick and the HAL's poll consumes what it
 * reports: polling twice would hand the event to the first reader and nothing to the second.
 */
static lv_indev_t *s_encoder;
static lv_indev_t *s_keypad;
static hb_reader_out_t s_last;
static bool s_last_valid;
#ifdef HB_HOST_BUILD
/* Rule 27: how many of the inputs the harness asked for the reader actually took. A line that reports what a press did
 * without saying whether the press arrived cannot tell a page at its end from a probe pressing nothing - the t-embed
 * read idle=7 for seven presses that were never delivered to anything. */
static int s_delivered;
int hb_input_indev_delivered(void) { return s_delivered; }
void hb_input_indev_delivered_reset(void) { s_delivered = 0; }
#endif
/* Which indevs have already been handed the cached sample. */
static bool s_seen[2];
enum { WHO_ENCODER = 0, WHO_KEYPAD = 1 };

/* N9: the cache used to be keyed on lv_tick_get(). The two indevs are separate timers, and the tick is read
 * before the HAL poll that takes real time on the device (an I2C read), so the second indev could see a later
 * millisecond, poll again, and find nothing: the first indev got the key and the keypad, which owns it, got an
 * empty poll. The harness reproduced it with a poll that costs 1 ms: a word typed on a T-Deck arrived as an empty
 * field. The cache is now keyed on who has read it. A new sample is taken when the asking indev has already
 * seen the current one, so each indev sees each sample exactly once, whatever the clock does between them. */
static const hb_reader_out_t *poll_once(int who)
{
    if (!s_last_valid || s_seen[who]) {
        hb_input_state_t st;
        hb_hal_input_poll(&st);
        hb_reader_map(&st, &s_last);
#ifdef HB_HOST_BUILD
        /* One per input, not per sample: a key is a down and an up, and counting the up would double every press. */
        if (s_last.key != HB_RK_NONE || s_last.ticks != 0) s_delivered++;
#endif
        s_last_valid = true;
        s_seen[0] = s_seen[1] = false;
    }
    s_seen[who] = true;
    return &s_last;
}

/* A press the toolkit has ended stays ended until the key comes up. Not host-only: the read callback uses it on every
 * build, and putting it inside the host block is what broke the device build (CI at d185d191). */
static bool s_press_spent;

void hb_input_indev_cancel_press(void)
{
    lv_indev_t *act = lv_indev_get_act();
    lv_indev_reset(NULL, NULL);
    if (act) {
        lv_indev_wait_release(act);
    }
    s_press_spent = true;
}

#ifdef HB_HOST_BUILD
/* What the encoder indev last reported, so a probe can say which way the press travelled instead of inferring it
 * from the frame. */
static int s_last_enc_state;
int hb_input_indev_last_enc_state(void) { return s_last_enc_state; }
#ifdef HB_HOST_BUILD
/* The live state, per read. hb_input_indev_last_enc_state() above is a latch - set on a press and never cleared - so a
 * harness that needs to date a release cannot use it: it reads 1 for the rest of the run whatever the stub did. This
 * accessor reports the state of the most recent read, both directions, so a probe can say which poll the press ended on
 * (Q724: the harness could see the ring move under a press but not when the press ended, which is the whole question). */
static int s_last_state;
static unsigned long s_reads;
int hb_input_indev_last_state(void) { return s_last_state; }
/* How many reads have happened at all. A state that never changes can be a press that never ends or a reader that
 * stopped reading, and those are different defects: this counter is what tells them apart. */
unsigned long hb_input_indev_reads(void) { return s_reads; }
#endif
#endif

/* HOLD: the progress arc, and the press it belongs to.
 *
 * The arc is an overlay on the top layer rather than part of any page: the gesture has to work on pages that have no
 * footer, and a page that does not know about the gesture cannot draw it. It carries no words, so it is not copy any
 * screen owns. It is drawn only while the gesture can still fire - on the lock screen there is nowhere to go back
 * to, so a filling arc there would promise a back that is refused.
 */
static hb_hold_t s_hold;
static lv_obj_t *s_hold_arc;

static void hold_arc_hide(void)
{
    if (s_hold_arc) lv_obj_add_flag(s_hold_arc, LV_OBJ_FLAG_HIDDEN);
}

static void hold_arc_show(uint32_t held)
{
    if (!s_hold_arc) {
        s_hold_arc = lv_arc_create(lv_layer_top());
        lv_obj_remove_flag(s_hold_arc, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(s_hold_arc, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_size(s_hold_arc, 44, 44);
        lv_obj_align(s_hold_arc, LV_ALIGN_BOTTOM_MID, 0, -6);
        lv_arc_set_rotation(s_hold_arc, 270);
        lv_arc_set_bg_angles(s_hold_arc, 0, 360);
        lv_arc_set_range(s_hold_arc, 0, 100);
        lv_obj_set_style_arc_width(s_hold_arc, 5, LV_PART_MAIN);
        lv_obj_set_style_arc_width(s_hold_arc, 5, LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(s_hold_arc, LV_OPA_TRANSP, LV_PART_KNOB);
        lv_obj_set_style_pad_all(s_hold_arc, 0, LV_PART_KNOB);
    }
    /* The span is guarded: a threshold of zero is a plant this gesture has to survive as a red test, not a
     * division by zero in the draw. */
    const uint32_t span = HB_HOLD_MS ? HB_HOLD_MS : 1u;
    lv_obj_remove_flag(s_hold_arc, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_hold_arc);
    lv_arc_set_value(s_hold_arc, (int32_t)((held * 100u) / span));
}

/* One rule for "this press is not the gesture's", and only one: the keypad owns the press on a board with keys, the
 * focused object owns it while the group is in edit mode (a field is being typed into), and the lock owns everything
 * because back from it has nowhere to go. Each of those is a way for input to be someone else's, and a caller that
 * adds a fourth must add it here rather than in a second condition beside this one - a hold that fires while a field
 * has focus is the same failure as a back that fires on a tap. */
static bool press_owned_elsewhere(bool key_owned_elsewhere)
{
    if (key_owned_elsewhere) return true;
    if (hb_lock_is_set()) return true;
    lv_group_t *g = hb_ui_group();
    return g && lv_group_get_editing(g);
}

/* One tick of the gesture. Called from the encoder's read callback, which LVGL runs once per tick, so the press is
 * timed by the same clock the indev uses. */
static void hold_tick(bool pressed, bool owned_elsewhere)
{
    const uint32_t now = lv_tick_get();
    /* The step runs once per tick and the trace reads its result: a trace that called the step a second
     * time to print it would advance the gesture it is measuring. */
    const int done = hb_hold_step(&s_hold, pressed, now, owned_elsewhere);
#ifdef HB_HOST_BUILD
    /* Q638: the gesture's own trace, one line per tick, so "the hold does not return" can be answered with
     * a log instead of a reading. HB_HOLD_TRACE=1 in the harness build only. */
    if (getenv("HB_HOLD_TRACE"))
        fprintf(stderr, "hold|t=%u|pressed=%d|owned=%d|held=%u|complete=%d\n",
                (unsigned)now, pressed ? 1 : 0, owned_elsewhere ? 1 : 0,
                (unsigned)hb_hold_held(&s_hold, now), done ? 1 : 0);
#endif
    if (done) {
        hold_arc_hide();
        hb_ui_back();
        return;
    }
    if (s_hold.pressed && !owned_elsewhere) hold_arc_show(hb_hold_held(&s_hold, now));
    else hold_arc_hide();
}

/* Q614: a key that only ever moves focus cannot read a page whose content is below the fold. When the focused object
 * scrolls and still has somewhere to go, the press becomes a scroll of that object and the focus stays where it is; at
 * the end of the scroll the press moves the focus exactly as it did before, so a page can be read to the bottom and then
 * stepped onto the row under it, and nobody is ever trapped inside a body. The step is a quarter of the object's own
 * height, which is LVGL's own step for a scroll key, so the two cannot be told apart. Opt-in by flag: an object that
 * does not carry SCROLL_WITH_ARROW keeps today's behaviour, so nothing else on any board changes. */
static bool scroll_focused(int dir)
{
    lv_group_t *g = hb_ui_group();
    lv_obj_t *f = g ? lv_group_get_focused(g) : NULL;
    if (!f) return false;
    if (!lv_obj_has_flag(f, LV_OBJ_FLAG_SCROLLABLE)) return false;
    if (!lv_obj_has_flag(f, LV_OBJ_FLAG_SCROLL_WITH_ARROW)) return false;
    const int32_t step = lv_obj_get_height(f) / 4;
    if (step <= 0) return false;
    const int32_t left = dir > 0 ? lv_obj_get_scroll_bottom(f) : lv_obj_get_scroll_top(f);
    if (left <= 0) return false;
    const int32_t by = left < step ? left : step;
    /* Q617: two defects in four lines, and the probe's own numbers carried both of them.
     *
     * The sign was the wrong way round. A press on NEXT scrolled the content DOWN - past its own top edge - and
     * lv_obj_scroll_by() does not clamp, so the offset ran away: -11, -22, -220 on the fixture. lv_obj_get_scroll_bottom()
     * is measured from that offset, so every press that overshot added its own step back to the distance remaining, the
     * body always reported more below it, and the key never reached the focus machinery. That is why no page in the tree
     * saturated and why the handoff could not be shown: the scroll was going the wrong way, off the top of the page.
     *
     * And the scroll has to be checked, not assumed. A body that will not move has nothing left to give, whatever its
     * extents say - the fixture's body reports 22 px of content below the fold and accepts 2 - so the offset is read
     * back and a press that moved nothing hands off to the focus. A page whose extents and whose behaviour disagree
     * then steps the focus instead of swallowing the key forever. */
    const int32_t was = lv_obj_get_scroll_y(f);
    lv_obj_scroll_by(f, 0, dir > 0 ? -by : by, LV_ANIM_OFF);
    return lv_obj_get_scroll_y(f) != was;
}

/* Q613 closed: is the ring on the edge object of the page's group? The page turn is decided here, beside the body's handoff,
 * so the two are one decision: the body scrolls while it can, the ring steps while there is an object after it, and the
 * page turns when there is not. NEXT is the key LVGL takes for focus movement and never forwards to a widget, so the
 * turn cannot live in a widget's key handler however the group is set. */
static bool ring_at_edge(int dir)
{
    lv_group_t *g = hb_ui_group();
    if (!g) return false;
    const int n = (int)lv_group_get_obj_count(g);
    lv_obj_t *f = lv_group_get_focused(g);
    if (!f || n <= 0) return false;
    return lv_group_get_obj_by_index(g, dir > 0 ? n - 1 : 0) == f;
}

/* Q705: the toolkit's own question, asked before the press is handed to it - see the call site. */
static bool encoder_press_would_vanish(void)
{
    lv_group_t *g = hb_ui_group();
    lv_obj_t *f = g ? lv_group_get_focused(g) : NULL;
    if (f == NULL) return false;
    if (lv_group_get_editing(g)) return false;
    if (lv_obj_is_editable(f)) return false;
    return lv_obj_has_flag(f, LV_OBJ_FLAG_SCROLLABLE);
}

static void encoder_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    const hb_reader_out_t *o = poll_once(WHO_ENCODER);
    data->enc_diff = o->ticks;
    /* Q614: a detent on a page whose focused body still has content below the fold scrolls that body instead of moving
     * the focus. The same handoff as the keypad's: the scroll happens first, the focus moves only once there is nothing
     * left to scroll. A turn of one detent is one step, and a fast spin of n detents is n steps, so the two readers
     * behave the same way a person would expect from either. */
    if (data->enc_diff != 0) {
        const int dir = data->enc_diff > 0 ? 1 : -1;
        int32_t left = data->enc_diff > 0 ? data->enc_diff : -data->enc_diff;
        while (left > 0 && scroll_focused(dir)) left--;
        /* Q613 closed: a detent with nothing left to scroll and the ring on the page's edge object turns the page, the same
         * handoff the keypad's NEXT makes one level up from the body. */
        if (left > 0 && ring_at_edge(dir) && hb_app_page_turn(dir)) left = 0;
        data->enc_diff = left == 0 ? 0 : dir * left;
    }
    /* A key event belongs to the keypad indev. On a board with both (the T-Deck declares a trackball and carries a
     * keyboard) reporting the same press here as well sends LV_KEY_ENTER to the focused widget, which submitted the
     * word being typed one letter in: the frame said "unknown command: he". The press is the encoder's only when
     * nothing came from the keys. */
    const bool key = o->key != HB_RK_NONE;
    /* Q554 closed: the suppression above is about a board that carries keys, where the keypad indev owns the key event and
     * reporting it here as well fires the focused widget twice. On a board with no keypad indev there is nothing
     * else to deliver it: the switch's press arrived as HB_KEY_PRESS, the reader calls that HB_RK_ENTER, and
     * suppressing it here meant the press reached no widget at all - the knob turned and nothing else happened.
     * The guard asks whether a keypad indev exists on this board, so the press is the encoder's own exactly where
     * nothing else can carry it. */
    const bool key_owned_elsewhere = key && s_keypad != NULL;
    /* Q705: a press LVGL will not take is answered here instead of vanishing. lv_indev.c's encoder press path (the
     * LV_KEY_ENTER branch, lv_indev.c:908-917) asks whether the focused object is editable or scrollable and, when it is
     * and the group is not editing, sends no event at all: no PRESSED, no KEY, no CLICKED. Every app page's body is
     * scrollable by construction, so on a rotary board the first press of every page died inside the toolkit. The two
     * facts are asked here rather than assumed, so this cannot drift from the toolkit's own condition. */
    /* The edge, not the level: the reader reports the switch as a state, so a press held across polls must move the
     * ring once and not once per poll.
     *
     * And only on a board where nothing else carries the press: `s_keypad == NULL`, the same ownership question Q554
     * settled for the press itself, not "this poll carried no key". A board with both readers reports the same physical
     * press to each of them on separate polls, so asking per-poll meant the ring moved here and the keypad's own KEY
     * event then landed on the action it had just reached - one press, two effects, and on the cardputer the page
     * navigated. Where a keypad indev exists, Q704's KEY event is the whole answer and this one stays out of it. */
    static bool s_enc_press_seen;
    if (!o->pressed) s_press_spent = false;
    const bool enc_press = o->pressed && s_keypad == NULL;
    bool press_spent = false;
    if (enc_press && !s_enc_press_seen && encoder_press_would_vanish()) press_spent = hb_app_forward_press();
    s_enc_press_seen = enc_press;
    /* One press, one effect. The press that moved the ring is spent here, so the toolkit is told the switch is up: were
     * it told PRESSED, LVGL would press the button the ring had just reached and then click it on release, and a single
     * press would both choose and fire the page's first action - a person could never pick one. On the keypad the same
     * press moves the ring and nothing else, and the two boards must not differ in what one press means. */
    data->state = (o->pressed && !key_owned_elsewhere && !press_spent && !s_press_spent) ? LV_INDEV_STATE_PRESSED
                                                                                          : LV_INDEV_STATE_RELEASED;
    if (o->pressed && !key_owned_elsewhere) data->continue_reading = false;
    /* The hold is the encoder's own press and nothing else: where a keypad indev owns the press, the keyboard's own
     * BACK key is the way back and this gesture must not fire from the same press. */
    hold_tick(data->state == LV_INDEV_STATE_PRESSED, press_owned_elsewhere(key_owned_elsewhere));
#ifdef HB_HOST_BUILD
    if (data->state == LV_INDEV_STATE_PRESSED) s_last_enc_state = 1;
#ifdef HB_HOST_BUILD
    s_last_state = (data->state == LV_INDEV_STATE_PRESSED) ? 1 : 0;
    s_reads++;
#endif
#endif
}

static void keypad_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    const hb_reader_out_t *o = poll_once(WHO_KEYPAD);
    data->continue_reading = false;
    data->key = 0;
    data->state = LV_INDEV_STATE_RELEASED;
    switch (o->key) {
    /* Q614: the press scrolls the page's own body while it can, and only moves the focus once it cannot. */
    /* Q613 closed: body, then page, then ring - the same rule at each level. A page with nothing to turn refuses, and the key
     * falls through to the focus exactly as it did before this row. */
    case HB_RK_NEXT:
        if (scroll_focused(1)) return;
        if (ring_at_edge(1) && hb_app_page_turn(1)) return;
        data->key = LV_KEY_NEXT;
        break;
    case HB_RK_PREV:
        if (scroll_focused(-1)) return;
        if (ring_at_edge(-1) && hb_app_page_turn(-1)) return;
        data->key = LV_KEY_PREV;
        break;
    case HB_RK_ENTER:
        data->key = LV_KEY_ENTER;
        break;
    case HB_RK_BACK:  data->key = LV_KEY_BACKSPACE; break;
    /* The arrows are the one key kind the keypad path forwards to the focused object as a key event
     * (lv_group_send_data, lv_indev.c:790-800). NEXT and PREV above are consumed for focus movement before
     * any object sees them, which is why a page that wants a turn implements hb_app_page_turn and a page
     * that wants a sideways key takes an arrow. */
    case HB_RK_LEFT:  data->key = LV_KEY_LEFT;      break;
    case HB_RK_RIGHT: data->key = LV_KEY_RIGHT;     break;
    /* A printable character goes to the focused widget as itself: that is what makes a field a field. */
    case HB_RK_CHAR:  data->key = (uint32_t)(unsigned char)o->ch; break;
    case HB_RK_NONE:
    default:
        return;
    }
    data->state = LV_INDEV_STATE_PRESSED;
}

/* True when this profile has keys: a matrix keyboard, an I2C keyboard MCU, or a board that declares rotation and
 * carries a keyboard beside it (the T-Deck). */
static bool board_has_keys(const hb_board_profile_t *p)
{
    if (!p) return false;
    if (p->input == HB_INPUT_KEYBOARD_I2C || p->input == HB_INPUT_KEYBOARD_MATRIX) return true;
    return p->kb_i2c_addr > 0;
}

void hb_input_indev_init_for(const hb_board_profile_t *p)
{
    if (s_encoder || s_keypad) return;
    hb_hold_init(&s_hold);
    hb_hal_input_init();
    if (!hb_hal_input_present()) return;
    const bool rotary = p && (p->input == HB_INPUT_ENCODER || p->input == HB_INPUT_TRACKBALL);
    if (board_has_keys(p)) {
        s_keypad = lv_indev_create();
        lv_indev_set_type(s_keypad, LV_INDEV_TYPE_KEYPAD);
        lv_indev_set_read_cb(s_keypad, keypad_read_cb);
        lv_indev_set_long_press_time(s_keypad, 600);
    }
    if (rotary || !s_keypad) {
        s_encoder = lv_indev_create();
        lv_indev_set_type(s_encoder, LV_INDEV_TYPE_ENCODER);
        lv_indev_set_read_cb(s_encoder, encoder_read_cb);
        lv_indev_set_long_press_time(s_encoder, 600);
    }
}

/* Which reader is driving the frame, for the record. A frame that was typed into says so, and a check can hold a
 * keyboard board to the keypad path rather than to whatever the harness happened to create. */
bool hb_input_can_type(void)
{
    /* Built-in keys are one source - asked of the profile, not of the indev pointer, because a page can be built before
     * the indevs exist (the harness builds one, opens a page and creates the reader after it). A serial keyboard backend
     * is the other, and it is asked rather than assumed: when the USB and BLE backends land they answer here too, and no
     * page changes. */
    if (board_has_keys(hb_profile_active())) return true;
    if (hb_hal_input_serial_present()) return true;
    return false;
}

const char *hb_input_indev_kind(void)
{
    if (s_keypad) return "keypad";
    if (s_encoder) return "encoder";
    return "none";
}

void hb_input_indev_init(void) { hb_input_indev_init_for(hb_profile_active()); }

void hb_input_indev_attach_group(lv_group_t *g)
{
    if (!g) return;
    if (s_encoder) lv_indev_set_group(s_encoder, g);
    if (s_keypad) lv_indev_set_group(s_keypad, g);
}
