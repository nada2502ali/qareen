#include "hb_screens.h"
#include "hb_bootfault.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_bootanim.h"
#include "hb_bootpic_px.h"
#include "hb_ui.h"
#include "hb_sys.h"
#include "hb_toolkit.h"
#include "hb_hal.h"
#include "hb_caps.h"
#include "hb_versions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The five-stage intro. Stage 1 is the mark, 2 the board, 3 the self test,
// 4 ready, 5 fail. A row is drawn only for hardware that answers: a step that
// cannot be probed shows "--", never a green OK it did not earn.

typedef enum { STEP_OK, STEP_FAIL, STEP_SKIP } step_state_t;

static lv_obj_t *s_root, *s_mark, *s_word, *s_meta, *s_rule, *s_board, *s_profile;
static lv_obj_t *s_rows[HB_BOOT_STEP_COUNT][4];
// How many step rows the last build actually drew: on a short panel the block is
// shorter than the step list, and the stage pass must not touch rows that were
// never created.
static int s_rows_drawn;
static lv_obj_t *s_footer[3];
/* Q451 closed: the note under the rows ("+N more steps" or "N of M steps unmeasured"). It is built with the rows and
 * hidden with them - at stage 1 it used to be the only thing on the panel besides the mark. */
static lv_obj_t *s_note;
static int s_stage;
static int s_forced = -1;
/* Q451 closed: the row that actually failed, found by the probe loop at build time, or -1 when every step that could be
 * probed answered. The halt used to be a literal (`stage == 5 && i > 2`), so whatever failed was drawn in the
 * third row - a frame that named a failure the device had not found. */
static int s_fail_row = -1;
/* Stage 1's arrival, on the two panels the artwork is fitted to. */
static lv_obj_t *s_pic;
/* Q451 closed: the fail frame's own objects. It is not the row block with one row inverted: the band names the step that
 * failed, two sentences under it say what it means and what to do, and no row is drawn at all (design 2.3, 2.4). */
static lv_obj_t *s_mark_fail, *s_fail_band, *s_fail_step, *s_fail_tag, *s_fail_l1, *s_fail_l2, *s_fail_bottom;
static bool s_fail_bottom_fits;

static uint8_t face_class(void)
{
    hb_geo_out_t g;
    hb_geo(lv_display_get_horizontal_resolution(NULL),
           lv_display_get_vertical_resolution(NULL), &g);
    return g.cls;
}

static const hb_faces_t *faces(void) { return &hb_faces[face_class()]; }

/* A18: the radio step asks whether this board has a radio, not whether something is holding one. It accepted
 * hb_hal_radio_owner() as evidence too, so an app that had taken the radio satisfied a boot probe - the probe
 * then reported a part present because a page was open, which is the opposite of what it is for. The owner is
 * still passed in, because the verdict is the thing worth being able to drive from a harness, and a parameter
 * the function ignores is how the next reader sees that the owner is not evidence. */
static step_state_t radio_step_verdict(bool radio_present, bool owner)
{
    (void)owner;   /* deliberately not evidence: holding the radio is not having one */
    return radio_present ? STEP_OK : STEP_FAIL;
}

#ifdef HB_HOST_BUILD
/* N8: the caller, not the verdict. This used to call radio_step_verdict() with two booleans, so a regression in the
 * step's own wiring - which state it reads, whether it asks the arbiter at all - passed the check that names the boot
 * step. probe_step(3) is the step now, and the holder is a real one: an app takes the radio through the arbiter. The
 * "no radio" state comes from the harness (HB_NO_RADIO), not from an argument, because the step reads the HAL. */
static step_state_t probe_step(int i, uint32_t *ms);

int hb_boot_radio_step_test(int hold, const char *holder)
{
    const char *who = (holder && holder[0]) ? holder : "wifi";
    hb_lease_t lease = HB_LEASE_NONE;
    bool held = false;
    if (hold) {
        (void)hb_hal_radio_acquire(who, HB_RADIO_SUBGHZ, HB_EFFECT_RADIO_RX, 0, &lease);
        held = true;
    }
    uint32_t ms = 0;
    const step_state_t st = probe_step(3, &ms);
    if (held) hb_hal_radio_give_back(&lease, &held, who);
    return st == STEP_OK ? 1 : 0;
}
#endif

static step_state_t probe_step(int i, uint32_t *ms)
{
    const hb_sys_state_t *st = hb_sys_state();
    *ms = 0;
#ifdef HB_HOST_BUILD
    // The render harness has no panel, no card and no radio. It must not show
    // a green OK for hardware that is not there.
    (void)st;
    /* Q396 closed: the harness has the panel it is drawing on and nothing else - no PSRAM, no card, no radio. It used
     * to answer OK for PSRAM as well, which put a green claim in every frame offered as proof. */
    /* Q451 closed: the fail state had no frame, and the reason was here - off a device every step answers SKIP, so
     * stage 5 was a branch nothing could draw and nobody had looked at. HB_BOOT_FAIL=<index> is the harness's
     * fixture: it makes the named step answer FAIL. What marks the frame is the record's own fixture:true, not a
     * tag on the glass: the SIM tag lives in the status strip, boot draws no strip, so fixture_tag:false is the
     * honest record of that, and T9 in check_layout.py fails when the field and the glass disagree either way. A
     * device never compiles this code. */
    /* N8: the radio step is the one the checks need to run, and it was inside this block - so probe_step(3) answered
     * SKIP off a device and the check drove radio_step_verdict() instead of the step that calls it. HB_BOOT_STEP_REAL=1
     * compiles the step's own case in and answers from the state the run set up (HB_NO_RADIO, the arbiter's holder),
     * which is the code the device runs. The frames keep their SKIP: the flag is unset when they are drawn, so no frame
     * gains a green claim from a harness that has no radio. */
    if (!(i == 3 && getenv("HB_BOOT_STEP_REAL"))) {
        if (i >= 1) {
            const char *ff = getenv("HB_BOOT_FAIL");
            if (ff && atoi(ff) == i) return STEP_FAIL;
            return STEP_SKIP;
        }
        *ms = 0;                  // no measurement exists off-device
        return STEP_OK;
    }
#endif
    /* Q396 closed: these durations were invented - 8 ms for the panel, 2 for PSRAM, 31 for the FAT volume, 64 for the
     * radio - and printed as if measured. A plausible number is worse than none: it survives review. Nothing is
     * reported as a duration until one is measured, and a step is OK only when a state the device reports proves
     * it. The file's own header said this from twelve lines away. */
    switch (i) {
    case 0: return STEP_OK;                                            // the panel we are drawing on
    case 1: return (st->psram_total_kb > 0) ? STEP_OK : STEP_FAIL;     // PSRAM the allocator can see
    case 2: return st->sd_ok ? STEP_OK : STEP_FAIL;                    // FAT volume, not SD
    case 3: {
        /* Q451 closed: FAIL only when the profile claims a radio. A board that never claimed a CC1101, an NFC reader or
         * an IR blaster has not failed anything, and as written this step made the fail frame the normal boot on
         * four of our five boards. The manifest carries the claim in its devices line, so this is the profile
         * answering for itself rather than a second list kept beside it. */
        const hb_caps_t *cap = hb_caps_active();
        if (!cap || !(cap->devices & HB_DEV_PROBE_MASK))
            return STEP_SKIP;
        return radio_step_verdict(st->radio_present, hb_hal_radio_owner()[0] != '\0');
    }
    case 4: *ms = 0;  return STEP_SKIP;                                // NFC not probed yet
    case 5: *ms = 0;  return STEP_SKIP;                                // device key not read yet
    default: return STEP_SKIP;
    }
}

/* Q451 closed: the three probes that can fail, and the two sentences each one owes the operator (design 2.2). Every action
 * is physical because nothing on this page reads a key: the PSRAM probe re-runs at boot, so a power cycle is the
 * retry and a module that stays invisible means the build or the profile does not match the board; the card is
 * mounted once at boot (hb_sys.c:73,106), so a card inserted later is not seen until the next one; with no radio the
 * firmware proceeds, and the line says so rather than inventing a key for a step that has nothing to press. */
typedef struct { const char *line1, *line2; } fail_say_t;
static const fail_say_t s_fail_say[HB_BOOT_STEP_COUNT] = {
    [1] = { "no PSRAM: runs on", "power cycle, then reflash" },
    /* Q458: step 2 fails on the internal FAT volume, not on a card - st->sd_ok is hb_hal_storage_mounted() and the
     * tree has no sdmmc, sdspi or ff_diskio path at all - so the old pair told the operator to insert a card and
     * power cycle, which is advice this firmware cannot honour on any of the five boards. The label above the lines
     * says STORAGE because that is what failed; the lines say what it costs and what to do about it, and the first
     * one keeps "runs on" so T10 can still hold the record to the glass. */
    /* UI-COPY-01 item 5: "no FAT" is the filesystem's name for itself and "power cycle" is a maintenance word; the
     * two lines say what it costs a person and what to do, in the words they would use. "runs on" stays because T10
     * holds the record to the glass on it. */
    [2] = { "runs on, saves nothing", "switch it off and on to retry" },
    [3] = { "no CC1101, NFC or IR", "continues without radio" },
};

static void show(bool on, lv_obj_t *o)
{
    if (!o) return;
    if (on) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* Q451 closed: the five beats, each one a state a frame can be a frame of.
 *   1 the mark alone, 2 the lockup and the identity block, 3 the self test, 4 ready, 5 stopped.
 * Every line below used to add and clear the same flag in the same call -
 * lv_obj_add_flag(x, stage >= 1 ? HIDDEN : HIDDEN) then lv_obj_clear_flag(x) - so the condition was dead,
 * stages 1-3 were byte-identical, and the mark never stood alone on any panel. */
static void stage_apply(int stage)
{
    if (stage < 1) stage = 1;
    if (stage > 5) stage = 5;
    s_stage = stage;
    /* Q451 closed: stage 5 is the fail frame, and it is a frame only when a probe actually failed. A caller that forces
     * stage 5 with nothing failed (the harness could) gets the ready composition rather than a band claiming a
     * failure nothing found. */
    const bool fail = (stage == 5) && (s_fail_row >= 0);

    /* Stage 1 is the picture when the panel is one the artwork is fitted to, and the
     * mark and the word it has always been when it is not: a face that fills the panel
     * has nowhere to put a wordmark, and a canvas that will not allocate still boots. */
    show(stage == 1 && !fail, s_pic);
    show(stage >= 1 && !fail && s_pic == NULL, s_mark);   // the mark stands alone at 1; at the fail beat its ink twin does
    show(fail, s_mark_fail);
    show(stage >= 2, s_word);                 // the lockup, then the identity block
    show(stage >= 2, s_meta);
    show(stage >= 3, s_rule);
    /* Q451 closed (design 2.3): BOARD and PROFILE are not drawn on the fail frame at any panel. On 240x135 they cost the
     * 34 px the band needs, and on the others they belong to the pass frame; the board tag has a home on Settings,
     * which already names BOARD and PROFILE. */
    show(stage >= 3 && !fail, s_board);
    show(stage >= 3 && !fail, s_profile);
    show(stage >= 3 && !fail, s_note);

    /* The rows: nothing before 3, all of them at 4, and none at all on the fail frame. A table with one row
     * inverted invites the reader to audit the other five, and they cannot act on any of them. */
    for (int i = 0; i < s_rows_drawn; i++) {
        const bool visible = (stage >= 3) && !fail;
        for (int c = 0; c < 4; c++) show(visible, s_rows[i][c]);
    }

    /* The footer belongs to the pass frame. At 5 it would put a READY line or the boot-fault headline under a band
     * that has already said what failed, and the fail frame's own two lines replace both. */
    show(stage >= 4 && !fail, s_footer[0]);
    show(stage == 4 && !fail, s_footer[1]);

    /* The fail frame's own objects. The step name and the two sentences are set here because the kind is not known
     * until the probes have run. */
    if (fail) {
        const fail_say_t *say = &s_fail_say[s_fail_row];
        lv_label_set_text(s_fail_step, hb_boot_steps[s_fail_row].label);
        lv_label_set_text(s_fail_l1, say->line1 ? say->line1 : "");
        lv_label_set_text(s_fail_l2, say->line2 ? say->line2 : "");
    }
    show(fail, s_fail_band);
    show(fail, s_fail_step);
    show(fail, s_fail_tag);
    show(fail, s_fail_l1);
    show(fail, s_fail_l2);
    show(fail && s_fail_bottom_fits, s_fail_bottom);
}

void hb_screen_boot_force_stage(int stage)
{
    s_forced = stage;
    /* A forced stage is a still frame. Freeze the arrival at its hold beat, or the dump
     * lands on whatever beat the timer reached - usually the exit. */
    if (s_pic) {
        hb_bootanim_stop(s_pic);
        hb_bootanim_show(s_pic, hb_bootanim_hold_beat());
    }
    stage_apply(stage);
}
int hb_screen_boot_stage(void) { return s_stage; }

/* The arrival calls this after its last beat. Stage 1 lasts as long as the picture
 * takes, which is 910 ms; on a panel with no picture the 220 ms tick is unchanged. */
static void intro_done(void)
{
    if (s_forced >= 0) return;
    if (s_stage == 1) {
        s_stage = 2;
        stage_apply(2);
    }
}

static void tick_cb(lv_timer_t *t)
{
    if (s_forced >= 0) { lv_timer_del(t); return; }
    /* With a picture up, the picture owns stage 1 and its own callback moves on: a
     * 220 ms tick would cut the arrival off at the third beat. */
    if (s_stage == 1 && s_pic) return;
    /* Q451 closed (design 2.5): the beats before the terminal frame are the ticks they always were, and the terminal
     * frame is held for its own token. This used to walk 1 to 5 in five 220 ms ticks whatever the probes answered,
     * so the ready frame - the only frame that says the device is up - was on the glass for one tick, and the fail
     * frame for none. Stage 5 is entered only when a probe returned FAIL: a device that shows READY and then a
     * fault has told the operator two things and one of them is false. */
    if (s_stage < 3) { s_stage++; stage_apply(s_stage); return; }
    if (s_stage == 3) {
        if (s_fail_row >= 0) {
            s_stage = 5;
            stage_apply(5);
            lv_timer_set_period(t, HB_INTRO_FAIL_MS);
        } else {
            s_stage = 4;
            stage_apply(4);
            lv_timer_set_period(t, HB_INTRO_READY_MS);
        }
        return;
    }
    /* Q451 closed: the terminal frame does not halt the device. After its dwell the boot hands over to whatever
     * hb_ui_after_boot decides - the launcher, or the recovery screen when the trust state demands it - and that
     * fact is one function, so the frame's copy and the harness's record cannot drift from the code. */
    if (hb_screen_boot_continues()) {
        hb_ui_after_boot();
        if (s_root) lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);
    }
    lv_timer_del(t);
}

int hb_screen_boot_continues(void)
{
    /* Q451 closed: what the device does after the fail frame. It is a function rather than a comment because the frame's
     * two sentences are checked against it: a device that continues must say so, and one that stopped must not.
     * The device continues: hb_ui_after_boot opens the launcher (hb_ui.c:366), or the recovery screen when
     * hb_boot_requires_recovery says the trust state is not one to run in. */
    return 1;
}

void hb_screen_boot_build(lv_obj_t *parent)
{
    s_root = parent;
    s_note = NULL;
    const hb_faces_t *f = faces();
    const hb_fonts_t *fonts = hb_fonts();
    int m = 8, y = 8;
    if (lv_obj_get_width(parent) < 300) m = 4;

    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);

    // stage 1: the mark, and the version line the design puts under it
    // the mark follows the class scale, not a fixed pixel count
    // The pair grows together: the wordmark steps with the mark (30 px at L,
    // 60 at XL) so it reads as the brand line, not a corner label.
    uint8_t cls = face_class();
    int mark_px = HB_INTRO_MARK_PX(cls);
    const hb_caps_t *cap = hb_caps_active();
    const char *bname = (cap && cap->board && cap->board[0]) ? cap->board : "unknown";
    const lv_font_t *wface = hb_font_for_cell(cls >= 3 ? 60 : cls == 2 ? 30 : cls == 1 ? 23 : 14);
    /* The arrival, at the panel's real size. The artwork exists at exactly two sizes;
     * on any other panel, or when the object cannot be created, stage 1 is the mark and
     * the word and the boot is what it was. The two colours are arguments, the way
     * hb_logo takes them, so the mark's frame rule swaps in one call when it lands. */
    const int pw = (int)lv_display_get_horizontal_resolution(lv_obj_get_display(parent));
    const int ph = (int)lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    const hb_bootpic_t *pic = NULL;
    if (pw == HB_BOOTPIC_TD_PANEL_W && ph == HB_BOOTPIC_TD_PANEL_H) pic = &hb_bootpic_td;
    else if (pw == HB_BOOTPIC_CP_PANEL_W && ph == HB_BOOTPIC_CP_PANEL_H) pic = &hb_bootpic_cp;
    s_pic = pic ? hb_bootanim(parent, pic, HB_C_TXT, HB_C_CYAN) : NULL;
    if (s_pic) {
        if (s_forced >= 0) {
            /* A forced stage is a still frame for the harness. Letting the arrival run
             * under the dump leaves the last beat - the exit - in the frame, which is a
             * screenshot of the picture leaving rather than of the boot. */
            hb_bootanim_show(s_pic, hb_bootanim_hold_beat());
        } else {
            hb_bootanim_start(s_pic, intro_done);
        }
    }

    /* The mark's accent comes from the frame it is on, not from a colour named here: on an alert frame the
     * accent pass draws in paper and the alert fill carries the message. */
    s_mark = hb_logo(parent, mark_px, HB_C_TXT, hb_mark_edge(HB_MARK_CLEAN));
    if (s_mark) lv_obj_align(s_mark, LV_ALIGN_TOP_LEFT, m, y);
    s_word = hb_label(parent, "QAREEN", HB_C_TXT, wface);
    lv_obj_align(s_word, LV_ALIGN_TOP_LEFT, m + mark_px + 10, y);
    // The version line named the T-Embed on every board: a Cardputer booted
    // claiming to be a T-Embed. It is built from the active profile and the
    // firmware's own version string, and it shortens rather than running off a
    // narrow panel into the margin.
    /* Q451 closed (his decision, 17:53): the band carries the version alone. It used to carry the board name too and
     * shortened to "0.4.0-dev  t-embed-cc1101" on the 170 px panels - the last string on the glass that reached
     * it shortened. The board tag is not lost: Settings names BOARD and PROFILE, which is the screen a person
     * goes to when they want to know what they are holding. A board id cut down to fit a band is the same
     * defect as a label cut down to fit a row, one level up. */
    char meta[64];
    snprintf(meta, sizeof meta, "%s", HB_FW_VERSION);
    s_meta = hb_label(parent, meta, HB_C_TXT2, fonts->f_xs);
    lv_obj_set_width(s_meta, lv_display_get_horizontal_resolution(lv_obj_get_display(parent))
                             - (m + mark_px + 10) - 4);
    lv_label_set_long_mode(s_meta, LV_LABEL_LONG_DOT);
    lv_obj_align(s_meta, LV_ALIGN_TOP_LEFT, m + mark_px + 10,
                 y + (mark_px > 30 ? mark_px : 30) + 2);

    // stage 2: the hairline, then the board and profile lines
    s_rule = lv_obj_create(parent);
    lv_obj_remove_style_all(s_rule);
    /* Q451 closed: lv_pct(100) is an encoded coordinate, not a number, so lv_pct(100) - 2 * m is not "the width less two
     * margins" - it clamped to the full panel and the hairline ran edge to edge, through both margins, on every
     * board. The width is computed in pixels here, and so is the failed row's band below. */
    lv_obj_set_size(s_rule,
                    (lv_coord_t)(lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 2 * m), HB_RULE);
    lv_obj_set_style_bg_color(s_rule, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_bg_opa(s_rule, LV_OPA_COVER, 0);
    // The block under the mark used to start at a fixed 74 px, which is right on
    // a 240 px panel and 24 px too low on a 135 px one, where it pushed the board
    // and profile lines into the footer. It starts where the version line ends,
    // with the designed gap kept where the panel has the room for it.
    lv_obj_update_layout(parent);
    const lv_coord_t dh0 = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    int top = (int)lv_obj_get_y(s_meta) + (int)lv_obj_get_height(s_meta) + (dh0 >= 200 ? 30 : 8);
    if (top < y + 40) top = y + 40;
    /* Q451 closed: on the 135 px panel the hairline landed 2 px into the version line's descenders - the gap it was
     * placed by (top - 6) assumed the 30 px gap the larger panels get. It never draws through the text now. */
    int rule_y = top - 6;
    const int meta_bottom = (int)lv_obj_get_y(s_meta) + (int)lv_obj_get_height(s_meta);
    if (rule_y < meta_bottom + 2) rule_y = meta_bottom + 2;
    lv_obj_align(s_rule, LV_ALIGN_TOP_LEFT, m, rule_y);

    /* Q393: the panel size is the first thing to go on a narrow board - the full line read "BOARD t-embed
     * 170x3..." on a 170 px panel, the same defect as the note below it, one row up. */
    /* Measured, not guessed: 320 px holds the full board, profile and lost-items lines; 240 and 170 do not, and
     * each truncated at the last word ("PROFILE cardputer - no scope - n..."). */
    const bool narrow_panel = lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) < 280;
    char bline[96];
    if (narrow_panel) snprintf(bline, sizeof bline, "BOARD  %s", bname);
    else snprintf(bline, sizeof bline, "BOARD  %s  %ux%u", bname,
                  (unsigned)(cap ? cap->width : 0), (unsigned)(cap ? cap->height : 0));
    /* Shortened here, by measurement, with a mark: the dot mode this relied on
     * drew no dots on either narrow panel, so the line was cut at the last word
     * that fitted and the frame looked finished. */
    const int32_t lw = lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 2 * m - 4;
    char bshort[128];
    hb_fit_line(bshort, sizeof bshort, bline, lw, fonts->f_xs);
    s_board = hb_label(parent, bshort, HB_C_TXT, fonts->f_xs);
    lv_obj_set_width(s_board, lw);
    lv_label_set_long_mode(s_board, LV_LABEL_LONG_DOT);
    lv_obj_align(s_board, LV_ALIGN_TOP_LEFT, m, top);
    char pline[96];
    if (narrow_panel) snprintf(pline, sizeof pline, "PROFILE %s", bname);
    else snprintf(pline, sizeof pline, "PROFILE %s  -  no scope  -  no device key", bname);
    char pshort[128];
    hb_fit_line(pshort, sizeof pshort, pline, lw, fonts->f_xs);
    s_profile = hb_label(parent, pshort, HB_C_TXT2, fonts->f_xs);
    lv_obj_set_width(s_profile, lw);
    lv_label_set_long_mode(s_profile, LV_LABEL_LONG_DOT);
    // Each line is placed from the box above it, measured, not from a font metric
    // guessed at build time: the small face is not the height of the cell it was
    // named after, and a 3 px guess put the profile line inside the board line.
    lv_obj_update_layout(parent);
    lv_obj_align(s_profile, LV_ALIGN_TOP_LEFT, m,
                 (int)lv_obj_get_y(s_board) + (int)lv_obj_get_height(s_board) + 2);
    lv_obj_update_layout(parent);

    // stage 3/4: the self test rows, one per step the firmware knows about
    int row_y = (int)lv_obj_get_y(s_profile) + (int)lv_obj_get_height(s_profile) + 6;
    int row_h = f->body.cell_h + 6;
    // The rows are pitched, not free: on a 240 px panel eight of them ran past
    // the footer and off the bottom, which also made the screen scroll and put a
    // scrollbar in the right margin. The pitch is now derived from the room the
    // footer leaves, and the name face follows the pitch, so the block fits the
    // panel it is drawn on instead of the panel it was designed on.
    // A boot screen is a fixed composition: it does not scroll, so an overflowing
    // block is a defect the reader cannot scroll away from, and the scrollbar it
    // used to raise also drew in the right margin.
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    const lv_coord_t dh = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    const int footer_top = (int)dh - 2 * (f->micro.cell_h + 2) - f->micro.cell_h - 4;
    int avail = footer_top - row_y;
    if (avail < 1) avail = 1;
    if (HB_BOOT_STEP_COUNT > 0 && row_h * HB_BOOT_STEP_COUNT > avail)
        row_h = avail / HB_BOOT_STEP_COUNT;
    const bool tight = row_h < f->body.cell_h + 6;
    const lv_font_t *name_f = tight ? fonts->f_xs : fonts->f_md;
    if (row_h < fonts->f_xs->line_height) row_h = fonts->f_xs->line_height;
    /* Q451 closed: a row's pitch has to hold the row. The name sits 3 px into its pitch and the line box is a full line
     * tall, so a pitch of 15 with 15 px type overlapped the row above by 3 px - invisible while the rows were text
     * on the page background, and unmissable the moment a failed row drew its warning band: the band clipped the
     * descenders of the row above it. The pitch now has the room, and the "how many fit" rule below draws fewer
     * rows instead of overlapping more of them. */
    const int min_pitch = (int)lv_font_get_line_height(name_f) + 4;
    if (row_h < min_pitch) row_h = min_pitch;
    // Eight steps at the minimum pitch do not fit under the header block on a
    // 240 px panel. The rows that fit are drawn and the last slot says how many
    // did not: a step that is not shown is named, not dropped.
    int draw = HB_BOOT_STEP_COUNT;
    int more = 0;
    memset(s_rows, 0, sizeof s_rows);
    if (row_h > 0 && row_h * draw > avail) {
        draw = avail / row_h;
        more = HB_BOOT_STEP_COUNT - draw;
        if (draw < 1) {
            // No room for even one row: draw none. One row squeezed into the
            // footer is a row nobody can read, and it draws over the line that
            // says the device is ready.
            draw = 0;
            more = HB_BOOT_STEP_COUNT;
        } else if (more > 0) {
            if (draw > 1) draw -= 1;
            else { draw = 0; more = HB_BOOT_STEP_COUNT; }
        }
    }
    /* Q451 closed: the failure is found by probing every step, not only the rows this panel has room to draw. On the
     * 135 px panel nothing is drawn, and the footer still has to name what stopped the boot instead of saying
     * READY - a frame that says the device is ready when it is not is the defect this whole file is about. */
    s_fail_row = -1;
    for (int i = 0; i < HB_BOOT_STEP_COUNT; i++) {
        uint32_t ms = 0;
        if (probe_step(i, &ms) == STEP_FAIL) { s_fail_row = i; break; }
    }
    int unmeasured = 0;
    for (int i = 0; i < draw; i++) {
        uint32_t ms = 0;
        step_state_t st = probe_step(i, &ms);
        /* Q396 closed: counted from the probe loop, never written as a literal - the row's whole point was that a
         * number nobody measured was printed as if it had been. */
        if (st == STEP_SKIP) unmeasured++;
        const char *name = hb_boot_steps[i].label;
        const char *detail = hb_boot_steps[i].bus;
        /* Q451 closed-adjacent, found by the device build: "OK  %u ms" is 9 to 18 bytes with a 32-bit
         * millisecond count, so a 16-byte buffer let the compiler's own analysis truncate the line on a
         * slow step - the exact class of defect this screen is about. The buffer holds the longest form. */
        char status[24];
        if (st == STEP_OK && ms > 0) snprintf(status, sizeof(status), "OK  %u ms", (unsigned)ms);
        else if (st == STEP_OK) snprintf(status, sizeof(status), "OK");
        else if (st == STEP_FAIL) snprintf(status, sizeof(status), "FAIL");
        else snprintf(status, sizeof(status), "--");

        lv_obj_t *bg = NULL;
        if (st == STEP_FAIL) {
            bg = lv_obj_create(parent);
            lv_obj_remove_style_all(bg);
            lv_obj_set_size(bg,
                            (lv_coord_t)(lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 2 * m),
                            row_h - 1);
            lv_obj_set_style_bg_color(bg, hb_hex(HB_C_WARN), 0);
            lv_obj_set_style_bg_opa(bg, LV_OPA_COVER, 0);
            lv_obj_align(bg, LV_ALIGN_TOP_LEFT, m, row_y + i * row_h);
        }
        s_rows[i][0] = bg;
        uint32_t fg = (st == STEP_FAIL) ? HB_C_BG : HB_C_TXT;
        uint32_t dg = (st == STEP_FAIL) ? HB_C_BG : HB_C_TXT2;
        s_rows[i][1] = hb_label(parent, name, fg, name_f);
        lv_obj_align(s_rows[i][1], LV_ALIGN_TOP_LEFT, m + 2, row_y + i * row_h + 3);
        // The bus column is bounded and shortens, or it is not drawn: at a fixed
        // 150 px the string ran past the status column and off a 170 px panel,
        // drawing "ST7789 / SPI 40 MHz" into "OK" and into the right margin.
        const int dcol = m + (tight ? 96 : 150);
        const int dw = (int)lv_display_get_horizontal_resolution(lv_obj_get_display(parent))
                       - dcol - 48 - 4;
        char dshort[96];
        hb_fit_line(dshort, sizeof dshort, detail, dw >= 40 ? dw : 0, fonts->f_xs);
        s_rows[i][2] = (dw >= 40) ? hb_label(parent, dshort, dg, fonts->f_xs) : NULL;
        // The bus detail moves with the name face instead of sitting at a fixed
        // 150 px: in the small face the name ends sooner and the two would
        // otherwise leave a gap wide enough to read as two columns of nothing.
        if (s_rows[i][2]) {
            lv_obj_set_width(s_rows[i][2], dw);
            lv_label_set_long_mode(s_rows[i][2], LV_LABEL_LONG_DOT);
            lv_obj_align(s_rows[i][2], LV_ALIGN_TOP_LEFT, dcol, row_y + i * row_h + 4);
        }
        s_rows[i][3] = hb_label(parent, status, fg, fonts->f_xs);
        lv_obj_align(s_rows[i][3], LV_ALIGN_TOP_RIGHT, -m - 2, row_y + i * row_h + 4);
    }

    s_rows_drawn = draw;
    if (more > 0 && row_y + fonts->f_xs->line_height <= footer_top) {
        char note[64];
        /* Q396 closed: this said "+1 more steps in Settings > Self test", which is both wrong grammar and a pointer to a
         * screen that does not exist - screen_settings.c has no self test. It says what is true: the steps did not
         * fit on this panel and are not shown. */
        snprintf(note, sizeof(note), "+%d more steps, not shown on this panel", more);
        s_note = hb_label(parent, note, HB_C_TXT2, fonts->f_xs);
        lv_obj_align(s_note, LV_ALIGN_TOP_LEFT, m, row_y + draw * row_h + 2);
    }

    /* Q396 closed: a column of "--" must not read as a fault, and must not read as silence either. A dash is the honest
     * mark for a step this panel cannot measure; the count of them is the honest summary, derived above. */
    if (more == 0 && unmeasured > 0 && row_y + draw * row_h + 2 + fonts->f_xs->line_height <= footer_top) {
        char um[48];
        snprintf(um, sizeof um, "%d of %d steps unmeasured", unmeasured, draw);
        s_note = hb_label(parent, um, HB_C_TXT2, fonts->f_xs);
        lv_obj_align(s_note, LV_ALIGN_TOP_LEFT, m, row_y + draw * row_h + 2);
    }

    // stage 4/5 footer
    /* Q384 closed: the boot's own warning takes this line. A device that booted with no settings store is not READY,
     * and this is the one screen an operator sees before anything else. */
    char ready[96];
    /* QAR-H13: the second footer line said "any key opens the launcher" and this page has no key handler - a
     * false claim about device behaviour on the page whose whole job is honest state. It says what actually
     * happens: the page advances itself and hides. Wiring a key path is its own row, because it cannot be
     * verified without a board and this project has none. */
    const char *second = narrow_panel ? "opens after the test" : "launcher opens when the self test ends";
    /* Narrow rows, measured: the full lines truncated at "READY scope none - u..." and "launcher opens when
     * th..." on a 170 px panel. Same rule as the board and profile rows - say less, but say all of it. */
    const char *ready_full = "READY  scope none  -  unsigned  -  radio idle";
    const char *ready_narrow = "READY  no scope";
    const char *fault = hb_boot_fault();
    if (fault[0]) {
        /* Q393: the headline, not the sentence. 756 px of text in a 158 px row left the operator reading "the
         * settings store did no" - the frame showed the half that does not carry the meaning. */
        const char *head = hb_boot_fault_headline_get();
        hb_fit_line(ready, sizeof ready, head[0] ? head : fault, lw, fonts->f_xs);
        s_footer[0] = hb_label(parent, ready, HB_C_WARN, fonts->f_xs);
        /* Q393: what was lost goes on the line under the headline, in words a person uses. */
        second = narrow_panel ? "PIN, grants, case, count" : "PIN, grants, case, count lost";
    } else {
        hb_fit_line(ready, sizeof ready, narrow_panel ? ready_narrow : ready_full, lw, fonts->f_xs);
        s_footer[0] = hb_label(parent, ready, HB_C_CYAN, fonts->f_xs);
    }
    /* Q779: the two footer lines were spaced by the micro cell height, which is smaller than the line height of the font
     * they are drawn in - so on every board "READY  no scope" and the line under it occupied the same pixels, text over
     * text on the fourth boot beat. The spacing is the font's own line height now, with the same 2 px the pair had, so
     * the two lines cannot be closer than the type is tall whatever the panel. */
    const int foot_line = fonts->f_xs->line_height + 2;
    lv_obj_align(s_footer[0], LV_ALIGN_BOTTOM_LEFT, m, -foot_line);
    char second_fit[96];
    hb_fit_line(second_fit, sizeof second_fit, second, lw, fonts->f_xs);
    s_footer[1] = hb_label(parent, second_fit, HB_C_TXT2, fonts->f_xs);
    lv_obj_align(s_footer[1], LV_ALIGN_BOTTOM_LEFT, m, 0);
    s_footer[2] = NULL;

    /* Q451 closed: the fail frame, built once and shown only at stage 5 (design 2.3). Top to bottom: the mark in ink on
     * ink, QAREEN, the version line, the hairline, the band, the consequence, the action, and the bottom line where
     * it clears the action by 6 px. The mark's accent edge goes dark here because accent means active and nothing
     * on this frame is active; at 16 px the two ink layers read as one solid silhouette, which is the mark's own
     * name. No board tag and no profile line: those are the pass frame's. */
    const int lh_xs = (int)fonts->f_xs->line_height;
    const int band_h = lh_xs + 3;
    const int band_y = rule_y + 6;
    const int band_w = (int)lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 2 * m;
    s_mark_fail = hb_logo(parent, mark_px, HB_C_TXT, HB_C_TXT);
    if (s_mark_fail) lv_obj_align(s_mark_fail, LV_ALIGN_TOP_LEFT, m, y);
    s_fail_band = lv_obj_create(parent);
    lv_obj_remove_style_all(s_fail_band);
    lv_obj_set_size(s_fail_band, band_w, band_h);
    lv_obj_set_style_bg_color(s_fail_band, hb_hex(HB_C_WARN), 0);
    lv_obj_set_style_bg_opa(s_fail_band, LV_OPA_COVER, 0);
    lv_obj_align(s_fail_band, LV_ALIGN_TOP_LEFT, m, band_y);
    /* The step name and FAIL are the band's own text, in paper on the alert fill, at the same inset from each end,
     * so the band reads as one row and not as a label with a word near it. */
    /* The band's two words are the band's own children, not two labels placed over it from the page. They were
     * siblings of the fill they sit on, so the record had the band and each word in the same pixels - the same
     * shape as a label over a row it does not belong to. Their offsets are the band's own inset, so the glass is
     * unchanged: 4 px from each end, and the same half-leading inside the fill. */
    const int band_inset_y = (band_h - lh_xs + 1) / 2;
    s_fail_step = hb_label(s_fail_band, "", HB_C_BG, fonts->f_xs);
    lv_obj_align(s_fail_step, LV_ALIGN_TOP_LEFT, 4, band_inset_y);
    s_fail_tag = hb_label(s_fail_band, "FAIL", HB_C_BG, fonts->f_xs);
    lv_obj_align(s_fail_tag, LV_ALIGN_TOP_RIGHT, -4, band_inset_y);
    /* Line 1 in dim says what the failure means, line 2 in ink says what to do. */
    const int l1_y = band_y + band_h + 4;
    s_fail_l1 = hb_label(parent, "", HB_C_TXT2, fonts->f_xs);
    lv_obj_align(s_fail_l1, LV_ALIGN_TOP_LEFT, m, l1_y);
    const int l2_y = l1_y + lh_xs + 3;
    s_fail_l2 = hb_label(parent, "", HB_C_TXT, fonts->f_xs);
    lv_obj_align(s_fail_l2, LV_ALIGN_TOP_LEFT, m, l2_y);
    /* The bottom line closes the frame and is drawn only where it clears line 2 by 6 px: at 240x135 it does not,
     * and a line that crowds the action is a second sentence competing with the one that matters. */
    const int bottom_y = (int)dh0 - m - lh_xs;
    s_fail_bottom_fits = bottom_y >= l2_y + lh_xs + 6;
    s_fail_bottom = hb_label(parent, "launcher opens next", HB_C_TXT2, fonts->f_xs);
    lv_obj_align(s_fail_bottom, LV_ALIGN_TOP_LEFT, m, bottom_y);

    stage_apply(1);
    lv_timer_create(tick_cb, 220, NULL);
}
