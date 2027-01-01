// Renders the real UI sources to PNG-ready frames. Not part of the firmware.
//
// Q397: what a frame proves about scroll, in the words it has to be read in. HB_SCROLL_PX puts a page
// at an offset, and the frame shows the rows that live there whole. It does not prove that a finger
// drags the page: there is no finger here. Every layout record carries that sentence in
// scroll_proves, so a frame cannot be read as evidence of a gesture it never made.
#include <stdio.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <time.h>
#include <dirent.h>
#include "hb_evidence.h"
#include "hb_scope.h"
#include <sys/stat.h>
#include "hb_sys.h"
#include "lvgl.h"
/* The filter a callback was installed for lives in the event descriptor, which LVGL keeps private. Reading it is
 * the difference between "this object has no draw callback" as a fact and as a guess (D150). */
#include "src/misc/lv_event_private.h"
#include "hb_host_display.h"
#include "hb_token.h"
#include "hb_scope.h"
#include "hb_hal.h"
#include "hb_config.h"
#include "hb_trust.h"
#include "hb_ui.h"
#include "hb_input_indev.h"
#include "hb_bootfault.h"
#include "hb_log.h"
#include <sys/stat.h>
#include "hb_boottrust.h"
#include "hb_toolkit.h"
#include "hb_widgets.h"
#include "hb_bootanim.h"
#include "hb_caps.h"
#include "hb_gauge.h"
#include "hb_lock.h"
#include "hb_netmgr.h"
#include "hb_screens.h"
#include "hb_perm.h"
#include "stubs.h"
#include "hb_app.h"
#include "hb_apps.h"
#include "hb_theme.h"
#include "hb_logo_px.h"
#include <math.h>

// The panel size is a runtime choice so the same sources can be rendered at the
// size a real board has. A 170x320 frame that is really an 800x480 frame scaled
// down proves nothing about the layout.
static int W = 800, H = 480;

/* Item 7: the display lives in host/port now, so a suite creates the same one this binary draws through. The framebuffer
 * is the module's; every read below goes through hb_host_display_fb(). */
#define s_fb (hb_host_display_fb())

static void settle(int ms)
{
    for (int t = 0; t < ms; t += 10) {
        lv_tick_inc(10);
        lv_timer_handler();
    }
}

// Printable ASCII only: the report is data, and one stray byte makes the whole
// file unreadable instead of one field wrong.
static void json_esc(FILE *j, const char *s)
{
    for (; s && *s; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch == '"' || ch == '\\') { fputc('\\', j); fputc(ch, j); }
        /* Q528: above 0x7F is the rest of a UTF-8 glyph, and on the 170 px boards the action bar is LV_SYMBOL
         * glyphs - four of them. Replacing them with '?' made the record say the bar was four unreadable cells, and
         * the bar checker passed it because it only asked that a cell be a string. Only control bytes are
         * unrepresentable here, and a second table of codepoints would be a second representation of the same
         * glyphs. */
        else if (ch >= 0x20) fputc(ch, j);
        else fputc('?', j);
    }
}

// Geometry, printed rather than guessed. The app page has to fit its panel by
// construction, so when it does not, the numbers say which box is claiming the
// height instead of leaving a magic constant to be moved around.
static void geom_tree(lv_obj_t *o, int depth)
{
    if (!o || depth > 9) return;
    const bool is_label = lv_obj_check_type(o, &lv_label_class);
    printf("%*s%s %d,%d %dx%d", depth * 2, "", is_label ? "label" : "obj",
           (int)lv_obj_get_x(o), (int)lv_obj_get_y(o),
           (int)lv_obj_get_width(o), (int)lv_obj_get_height(o));
    if (is_label) {
        const char *t = lv_label_get_text(o);
        printf("  \"%s\"", t ? t : "");
    }
    printf("%s\n", lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) ? "  [hidden]" : "");
    uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n && i < 12; i++) geom_tree(lv_obj_get_child(o, i), depth + 1);
}

// Every visible label with its absolute box. A report of boxes can say a band is
// missing, which no amount of margin checking can: the two defects this was
// written for were bands that had quietly left the screen while the frame still
// looked finished.
static int scrolled_ancestor_y(lv_obj_t *o);
static lv_obj_t *find_label_prefix(lv_obj_t *o, const char *prefix);

/* the cut-label row: how a page reaches a label it cut. This used to be a constant "none", justified by a
 * sentence that was false: "the product has no page that scrolls yet". The settings page sets LV_DIR_VER and an
 * active scrollbar on its body, and on a 240 px panel that body is about 830 px tall, so every row below the fold
 * was recorded as lost while a person could scroll to it. A gate that answers "none" for a page that scrolls is
 * worse than no gate: it invents a defect on every new row and it hides the real question, which is whether the
 * cut part is reachable. "reach" is now read from the frame: a label whose overflow sits under an ancestor that
 * scrolls vertically says "scroll", and only a label that nothing can bring back says "none".
 *
 * Which edge was lost is asked too, and the answer is: only a cut at the bottom is reachable this way. A
 * downward scroll brings back what ran off the bottom; it cannot bring back something above the start of a
 * page that cannot scroll above its own start. The four labels this distinction moved from "scroll" to "none"
 * were exactly that: the cardputer lock screen, two labels in lock and two in lockset-entry, cut at the top -
 * LOCKED sitting wholly above the viewport at y2 = -24, and the PIN line with its top 15 px above it at
 * y1 = -15. Neither overflowed sideways: x2 = 217 against a parent edge at 235. So the rule is "scroll" only
 * when own.y2 > vis.y2, and the first version of this comment, which explained the change as a sideways cut,
 * was wrong about its own diff.
 *
 * The harness knob stays, because the rule's second direction still has to be provable on a real frame rather
 * than argued: HB_REACH=none makes one frame claim a reach it does not have, and the rule fails. */
static const char *reach_override(void)
{
    const char *r = getenv("HB_REACH");
    return (r && r[0]) ? r : NULL;
}

/* What kind of object this is, by name. The containment rule has to say WHICH thing left its parent, and a box
 * with no name is a coordinate nobody can act on - "object 12 overflowed object 7" is not a finding. The class is
 * asked through lv_obj_check_type, which is public and walks the real class chain, so a widget derived from
 * lv_obj answers "obj" rather than a name this file invented for it. */
static const char *obj_kind(lv_obj_t *o)
{
    if (lv_obj_check_type(o, &lv_label_class))    return "label";
    if (lv_obj_check_type(o, &lv_image_class))    return "image";
    if (lv_obj_check_type(o, &lv_bar_class))      return "bar";
    if (lv_obj_check_type(o, &lv_arc_class))      return "arc";
    if (lv_obj_check_type(o, &lv_line_class))     return "line";
    if (lv_obj_check_type(o, &lv_table_class))    return "table";
    if (lv_obj_check_type(o, &lv_textarea_class)) return "textarea";
    if (lv_obj_check_type(o, &lv_switch_class))   return "switch";
    if (lv_obj_check_type(o, &lv_roller_class))   return "roller";
    if (lv_obj_check_type(o, &lv_dropdown_class)) return "dropdown";
    if (lv_obj_check_type(o, &lv_button_class))   return "button";
    return "obj";
}

/* D150: whether an object paints anything at all, read from the object at render time as a conjunction that fails
 * closed. Five facts, each one a way an object can put ink on the glass: a draw event of any kind installed on it (a
 * callback filtered to LV_EVENT_ALL counts, because it receives the draw events too), a background opacity that is
 * not transparent, and a border, shadow or outline width that is not zero. The record names which of the five failed,
 * so a reader can see why an object counted as painting rather than taking a boolean on trust. A label carries no
 * "pt" at all: its class draws its text, so it always paints, and an absent record is read as painting.
 *
 * One arm is read and never exercised in this tree: shadow width. No object here sets a shadow, so every record reads
 * sw 0 and the arm has never been seen to fail. It is kept because an object with a shadow paints, and a reader should
 * not take the arm's presence as evidence that it was tested. How often each arm fires is a measurement of one tree at
 * one moment, so it belongs in a report with its date and not in this comment, where it would go stale in place. */
static int event_paints(lv_obj_t *o)
{
    uint32_t n = lv_obj_get_event_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_event_dsc_t *dsc = lv_obj_get_event_dsc(o, i);
        if (!dsc) return 1;
        uint32_t f = dsc->filter & ~(uint32_t)LV_EVENT_PREPROCESS;
        if (f == (uint32_t)LV_EVENT_ALL) return 1;
        switch ((lv_event_code_t)f) {
        case LV_EVENT_COVER_CHECK:
        case LV_EVENT_REFR_EXT_DRAW_SIZE:
        case LV_EVENT_DRAW_MAIN_BEGIN:
        case LV_EVENT_DRAW_MAIN:
        case LV_EVENT_DRAW_MAIN_END:
        case LV_EVENT_DRAW_POST_BEGIN:
        case LV_EVENT_DRAW_POST:
        case LV_EVENT_DRAW_POST_END:
        case LV_EVENT_DRAW_TASK_ADDED:
            return 1;
        default:
            break;
        }
    }
    return 0;
}

static void emit_paint_facts(lv_obj_t *o, FILE *j)
{
    const int draw = event_paints(o);
    const int opa  = lv_obj_get_style_bg_opa(o, LV_PART_MAIN) != LV_OPA_TRANSP;
    const int bw   = lv_obj_get_style_border_width(o, LV_PART_MAIN) != 0;
    const int sw   = lv_obj_get_style_shadow_width(o, LV_PART_MAIN) != 0;
    const int ow   = lv_obj_get_style_outline_width(o, LV_PART_MAIN) != 0;
    const int paints = draw || opa || bw || sw || ow;
    fprintf(j, ",\"pt\":{\"draw\":%d,\"opa\":%d,\"bw\":%d,\"sw\":%d,\"ow\":%d,\"paints\":%d,\"why\":\"",
            draw, opa, bw, sw, ow, paints);
    const char *sep = "";
    if (draw) { fprintf(j, "%sdraw", sep); sep = ","; }
    if (opa)  { fprintf(j, "%sopa", sep);  sep = ","; }
    if (bw)   { fprintf(j, "%sbw", sep);   sep = ","; }
    if (sw)   { fprintf(j, "%ssw", sep);   sep = ","; }
    if (ow)   { fprintf(j, "%sow", sep); }
    fprintf(j, "\"}");
}

/* The ink a face actually produces for a string: the union of its glyph boxes around the baseline, which is not the
 * font's line height. montserrat_5 is 7 px on a 2 px base line and a label boxed to the line height cut the bottom row
 * off every glyph, on two pages, and no record said so. Written per label so a check can compare the drawn box with the
 * ink without parsing a font file and without a renderer. */
static int text_ink_h(const lv_font_t *f, const char *t, int *out_top, int *out_bottom)
{
    if (out_top) *out_top = 0;
    if (out_bottom) *out_bottom = 0;
    if (!f || !t) return 0;
    int top = 0, bottom = 0, seen = 0;
    for (const char *q = t; *q; q++) {
        lv_font_glyph_dsc_t d;
        if (!lv_font_get_glyph_dsc(f, &d, (uint32_t)(unsigned char)*q, 0)) continue;
        if (d.box_h == 0) continue;
        const int g_top = d.ofs_y, g_bot = d.ofs_y + d.box_h;
        if (!seen || g_top < top) top = g_top;
        if (!seen || g_bot > bottom) bottom = g_bot;
        seen = 1;
    }
    if (out_top) *out_top = seen ? top : 0;
    if (out_bottom) *out_bottom = seen ? bottom : 0;
    return seen ? bottom - top : 0;
}

static void collect_texts(lv_obj_t *o, FILE *j, int *count, int depth, lv_area_t clip,
                          int scroll_mask, lv_area_t parent_box, lv_obj_t *parent, int parent_index)
{
    if (!o || depth > 8) return;
    // Visibility is inherited: a label inside a hidden chip is not on the screen,
    // and reading its stale coordinates is how a check starts inventing defects.
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    // The clip is inherited too. A label scrolled half out of its panel keeps its
    // absolute box, and two of those boxes overlap while neither is drawn twice.
    // "v" says the label is wholly inside every ancestor: only those can be
    // compared with each other.
    // A hidden object draws nothing, so it cannot clip, overflow or cut a line.
    // It still holds the box the last layout gave it, and reporting that box is
    // how a shed status-bar item kept failing the sweep from a position nobody
    // could see.
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
    lv_area_t own;
    lv_obj_get_coords(o, &own);
    lv_area_t vis = clip;
    if (own.x1 > vis.x1) vis.x1 = own.x1;
    if (own.y1 > vis.y1) vis.y1 = own.y1;
    if (own.x2 < vis.x2) vis.x2 = own.x2;
    if (own.y2 < vis.y2) vis.y2 = own.y2;
    const int whole = (own.x1 >= clip.x1 && own.x2 <= clip.x2 &&
                       own.y1 >= clip.y1 && own.y2 <= clip.y2);
    /* "scrolls" is asked of the direction, not of the flag: a strip that scrolls sideways cannot bring back a
     * line that ran off the bottom, so it is not a way to reach the rest of a label. */
    const int scrolls = scroll_mask ||
                        (lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) &&
                         (lv_obj_get_scroll_dir(o) & LV_DIR_VER));
    /* Q851: the parent's own scroll range, read from the parent, for the containment rule. An object that leaves
     * its parent's box is reachable only if the parent can travel far enough to bring it back, and "far enough" is
     * a number the parent owns - lv_obj_get_scroll_top/bottom/left/right, the same numbers LVGL's own scrollbar
     * rule reads. Reconstructing it from the children's boxes is the sum D145 forbids, and it was wrong the first
     * time this was asked: a region that scrolls is not a region whose children are inside it. */
    const int p_st = parent ? (int)lv_obj_get_scroll_top(parent)    : 0;
    const int p_sb = parent ? (int)lv_obj_get_scroll_bottom(parent) : 0;
    const int p_sl = parent ? (int)lv_obj_get_scroll_left(parent)   : 0;
    const int p_sr = parent ? (int)lv_obj_get_scroll_right(parent)  : 0;
    const int p_d  = parent ? (int)lv_obj_get_scroll_dir(parent)    : 0;
    /* The entry this object will occupy if it emits one. A child names its nearest emitted ancestor, so a rule can
     * print the parent's kind and box beside the child's rather than leaving a bare rectangle. */
    const int my_index = *count;
    int child_parent_index = parent_index;
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *t = lv_label_get_text(o);
        lv_area_t a;
        lv_obj_get_coords(o, &a);
        if (t && t[0] && a.x2 > a.x1 && a.y2 > a.y1) {
            fprintf(j, "%s{\"t\":\"", (*count)++ ? "," : "");
            for (const char *q = t; *q; q++) {
                unsigned char ch = (unsigned char)*q;
                if (ch == '"' || ch == '\\') fprintf(j, "\\%c", ch);
                else if (ch < 0x20) fputc(' ', j);
                else fputc(ch, j);
            }
            // "tw" is the width the string needs on one line, "lm" its long mode,
            // "sh" the height its own content needs once wrapped, and "sc" whether
            // an ancestor scrolls. With those four a check can tell a line that
            // was shortened from one that was cut, and a box that is scrolled from
            // one that is clipped by a parent that will never show the rest.
            const lv_font_t *f = lv_obj_get_style_text_font(o, LV_PART_MAIN);
            // "lh" is the line box of the face, and "vy1"/"vy2" the part of the
            // box that survives the clip. With those a check can ask the question
            // this report could not answer before: is the visible part of a cut
            // line a whole number of lines, or is the frame showing a slice of one.
            /* the cut-label row: "reach" says how a page reaches the part of a label that is cut. It is written here, at the
             * label, because that is where the cut is known, and it defaults to "none" - the honest default: a page
             * that says nothing about reaching its content has not shown that it can. A page that scrolls sets it,
             * and the rule in check_layout.py reads a generated baseline two ways so the file can only shrink. */
            /* Q292: "tr" says the toolkit cut this text, and it is written here because this is where the label
             * is in hand. The rect registry carries the same flag for the labels the toolkit measured, and the
             * strip's note is in no rect - so T8's "untruncated" clause read a field that did not exist on the
             * array it was reading and passed everything. A one pixel tolerance, because a chip's box is
             * measurably narrower than its own text by that much and that is rounding, not a cut: the fixture
             * frames report tr 0 on every board. */
            const int tw_px = (int)lv_text_get_width(t, strlen(t), f, 0);
            const int box_px = (int)(a.x2 - a.x1);
            const lv_label_long_mode_t lm = lv_label_get_long_mode(o);
            const int cut = (lm == LV_LABEL_LONG_DOT || lm == LV_LABEL_LONG_SCROLL ||
                             lm == LV_LABEL_LONG_SCROLL_CIRCULAR) && tw_px > box_px + 1;
            /* The reach answer asked one edge, and for a label above the window that edge is an identity: vis is the
             * intersection of the clip with the label's own box, so a label scrolled off the top has vis.y2 == own.y2
             * by construction and the test "vis.y2 < own.y2" can never be true for it. Every row the settings sheet
             * had scrolled past therefore read as "nothing is cut, nothing to reach" - 52 of them in one frame - while
             * the region that held them had travelled 737 px and could travel back.
             *
             * So the question is asked of both edges: a label is reachable when its bottom is cut and the region
             * scrolls, or when it sits above the window and the page has travelled. One expression, one value: the
             * answer the rule reads and the string the record carries are this variable. */
            const int above = own.y1 < vis.y1 && scrolled_ancestor_y(o) > 0;
            const int cut_bottom = vis.y2 < own.y2;
            const char *reach_s = reach_override() ? reach_override()
                                 : ((scrolls && (cut_bottom || above)) ? "scroll" : "none");
            int ink_top = 0, ink_bot = 0;
            const int ink_h = text_ink_h(f, t, &ink_top, &ink_bot);
            fprintf(j, "\",\"tr\":%d,\"x1\":%d,\"y1\":%d,\"x2\":%d,\"y2\":%d,\"v\":%d,"
                       "\"tw\":%d,\"lm\":%d,\"sh\":%d,\"sc\":%d,\"px1\":%d,\"py1\":%d,\"px2\":%d,\"py2\":%d,\"psc\":%d,\"miss\":%u,"
                       "\"lh\":%d,\"ink\":%d,\"it\":%d,\"ib\":%d,\"bl\":%d,\"vy1\":%d,\"vy2\":%d,\"st\":%d,\"sb\":%d,\"sl\":%d,\"sr\":%d,\"pd\":%d,"
                       "\"pi\":%d,\"cls\":\"%s\",\"role\":\"%s\",\"reach\":\"%s\"",
                    cut, (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2, whole ? 1 : 0,
                    tw_px, (int)lm, (int)lv_obj_get_self_height(o),
                    scrolls ? 1 : 0,
                    (int)parent_box.x1, (int)parent_box.y1, (int)parent_box.x2, (int)parent_box.y2,
                    lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE) ? 1 : 0,
                    (unsigned)hb_text_first_missing(f, t),
                    f ? (int)f->line_height : 0, ink_h, ink_top, ink_bot, f ? (int)f->base_line : 0,
                    (int)vis.y1, (int)vis.y2,
                    /* The numbers LVGL's own scrollbar rule reads (lv_obj_scroll.c:480). reach above is a
                     * geometric claim; these say whether the renderer agrees there is anything to scroll. */
                    p_st, p_sb, p_sl, p_sr, p_d,
                    parent_index, obj_kind(o), hb_ui_role_of(o) ? hb_ui_role_of(o) : "",
                    reach_s);
            child_parent_index = my_index;
            const char *src = hb_app_row_label_src(o);
            if (src && src[0]) {
                fprintf(j, ",\"src\":\"");
                for (const char *q = src; *q; q++) {
                    unsigned char ch = (unsigned char)*q;
                    if (ch == '"' || ch == '\\') fprintf(j, "\\%c", ch);
                    else if (ch < 0x20) fputc(' ', j);
                    else fputc(ch, j);
                }
                fprintf(j, "\"}");
            } else {
                fprintf(j, "}");
            }
        }
    }
    else {
        /* Q850, as it should have been written. The emission landed on 2026-12-15 with its else bound to the INNER
         * test - "this label has text" - so it fired for an empty label and never for a container: every frame's
         * container objects were still thrown away, and the sweep was green because the rule that would have read
         * them had not been written yet. Measured before the fix: 24 entries carrying "o" across 315 frames, every
         * one of them an empty label, and no panel, band, dot or rule in any record. Now the else belongs to the
         * class test, and an empty label emits nothing because it draws nothing. */
        const int32_t bw = (int32_t)(own.x2 - own.x1), bh = (int32_t)(own.y2 - own.y1);
        if (bw > 0 && bh > 0) {
            fprintf(j, "%s{\"o\":1,\"x1\":%d,\"y1\":%d,\"x2\":%d,\"y2\":%d,\"v\":%d,"
                       "\"px1\":%d,\"py1\":%d,\"px2\":%d,\"py2\":%d,\"psc\":%d,"
                       "\"st\":%d,\"sb\":%d,\"sl\":%d,\"sr\":%d,\"pd\":%d,\"pi\":%d,\"cls\":\"%s\",\"role\":\"%s\"",
                    (*count)++ ? "," : "",
                    (int)own.x1, (int)own.y1, (int)own.x2, (int)own.y2, whole ? 1 : 0,
                    (int)parent_box.x1, (int)parent_box.y1, (int)parent_box.x2, (int)parent_box.y2,
                    lv_obj_has_flag(parent, LV_OBJ_FLAG_SCROLLABLE) ? 1 : 0,
                    p_st, p_sb, p_sl, p_sr, p_d, parent_index, obj_kind(o),
                    hb_ui_role_of(o) ? hb_ui_role_of(o) : "");
            emit_paint_facts(o, j);
            /* The arc's inner content region: the box its own stroke leaves for whatever the page draws inside it. A
             * gauge puts its value, its unit and its two ends inside its arc, and that is the widget's design rather
             * than two boxes fighting for pixels - so the region is declared here, from the widget's own stroke width,
             * and the overlap rule reads it in place of the bounding box. Same rule as reading a component's edge
             * instead of a sum that reconstructs it. */
            if (lv_obj_check_type(o, &lv_arc_class)) {
                const int32_t aw = (int32_t)lv_obj_get_style_arc_width(o, LV_PART_MAIN);
                fprintf(j, ",\"inner\":[%d,%d,%d,%d]",
                        (int)(own.x1 + aw), (int)(own.y1 + aw), (int)(own.x2 - aw), (int)(own.y2 - aw));
            }
            fprintf(j, "}");
            child_parent_index = my_index;
        }
    }

    uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++)
        collect_texts(lv_obj_get_child(o, i), j, count, depth + 1, vis, scrolls, own, o, child_parent_index);
}

// What each page must be able to say, declared beside the frame it belongs to.
// The checker fails a frame missing any of these, on every board it is rendered
// at: a fact that does not fit is a layout bug, not a fact that may leave.
// The app box: the options surface is the same object in every application, so
// the frame is expected to carry its counter and the first of its actions.
/* The mission screen is five pages, so the expectation is per page: one list for the whole screen would ask
 * every page for the other four pages' rows, and a page would fail the sweep for doing the right thing. Each
 * list is the rows that page draws in every state the sweep renders. State-aware by omission: "Last save" is
 * not here because it exists only after a save (s_have_last in app_mission.c), and "Assessment" is not here
 * because the row shortens to "Scope" on a 170 px card. The check reads the whole tree, so a row below the
 * fold on a short board still counts as present while a row that stopped being built does not.
 *
 * The counter in the title ("STATE 1/5") is not in these lists: a compact panel drops its title (hb_app_panel),
 * and the cardputer is compact, so asking for it would be asking a page for something it is right not to draw. */
/* Q780: the first page's state block draws one sentence, and which sentence depends on whether the device trusts a
 * key - so one list for the page asserted the unprovisioned sentence on a provisioned device and reported the row as
 * missing when the page was right not to draw it. The expectation is now the sentence the page itself drew for the
 * state it is in, read from the app rather than copied here, and the sentence the other state would have drawn is
 * asserted absent in that state's own words. Neither state stands in for the other, and no assertion is dropped. */
/* Q789: the mission page's own words, read from the app rather than copied here. */
/* Q15: the band a page reserved, measured from the widgets rather than asked for. The page stores its sentence
 * (hb_sheet_say_note_text) and reserves a row for it (hb_sheet_say_row); this walks the page it drew and returns the
 * text of the label that actually sits inside that row, "" when nothing does. A page that reserved the row and drew
 * nothing therefore answers "" and the band-drawn gate fails it, which is the reading Q15 needed and did not have: the
 * record agreed with the stored text while the glass showed a gap. */
static void band_walk(lv_obj_t *o, int top, int bot, char *out, size_t cap)
{
    if (!o || out[0]) return;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o) && !out[0]; i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (!c) continue;
        if (lv_obj_check_type(c, &lv_label_class)) {
            lv_area_t a;
            lv_obj_get_coords(c, &a);
            const char *t = lv_label_get_text(c);
            /* Whole label inside the row: a label half over the edge is the defect this reads for, and the body's
             * first row starts below bot, so a label that straddles both is neither the band nor a row. */
            if (t && t[0] && a.y1 >= top && a.y2 <= bot) {
                snprintf(out, cap, "%s", t);
                return;
            }
        }
        band_walk(c, top, bot, out, cap);
    }
}

/* What authorised this frame, for the record. The strip tells a person and this tells a program, and both say the
 * same thing: a frame drawn under the harness's fixture key is a fixture frame, and a record that named only the
 * scope would let a reader assume the stronger claim. NULL means no token was installed, which is a different
 * statement from "a token with an empty scope". */
static const char *s_authority_source;
static char s_authority_scope[64];
static const char *s_mission_unprovisioned[2];
static const char *s_mission_trusted[2];
static const char *s_mission_expect[2];
static const char *s_mission_absent[3];
#ifdef HB_HOST_BUILD
extern const char *hb_app_mission_trust_line(void);
extern hb_trust_state_t hb_app_mission_trust_state(void);
extern const char *const *hb_app_mission_row_words(int page);
extern const char *hb_app_mission_unprovisioned_words(void);
extern const char *hb_app_mission_trusted_prefix(void);
#endif
static const char *const *mission_state_expect(void)
{
    const char *drawn = hb_app_mission_trust_line();
    if (drawn == NULL || !drawn[0]) {
        /* The page drew no trust sentence at all, which is the defect this list exists to catch: the expectation is
         * the unprovisioned sentence, so a page that says nothing about its state fails rather than passes empty. */
        s_mission_expect[0] = hb_app_mission_unprovisioned_words();
        s_mission_expect[1] = NULL;
        return s_mission_expect;
    }
    s_mission_expect[0] = drawn;
    s_mission_expect[1] = NULL;
    return s_mission_expect;
}
static const char *const *mission_state_absent(void)
{
    hb_trust_state_t ts = hb_app_mission_trust_state();
    s_mission_unprovisioned[0] = hb_app_mission_unprovisioned_words();
    s_mission_unprovisioned[1] = NULL;
    s_mission_trusted[0] = hb_app_mission_trusted_prefix();
    s_mission_trusted[1] = NULL;
    if (ts == HB_TRUST_TRUSTED) {
        s_mission_absent[0] = s_mission_unprovisioned[0];
        s_mission_absent[1] = NULL;
        return s_mission_absent;
    }
    if (ts == HB_TRUST_UNPROVISIONED) {
        s_mission_absent[0] = s_mission_trusted[0];
        s_mission_absent[1] = NULL;
        return s_mission_absent;
    }
    /* A refusal state draws its own sentence: neither of the other two belongs on that page. */
    s_mission_absent[0] = s_mission_unprovisioned[0];
    s_mission_absent[1] = s_mission_trusted[0];
    s_mission_absent[2] = NULL;
    return s_mission_absent;
}
/* Q789: the mission pages' row words come from app_mission.c, which is where they are drawn from. */
#define W_MISSION_COUNTS hb_app_mission_row_words(1)
#define W_MISSION_RECORD hb_app_mission_row_words(2)
#define W_MISSION_OWNER  hb_app_mission_row_words(3)
/* The caveat page carries one string, and it is the app's own: the expectation is read from app_mission.c rather
 * than copied here, where it would be a second structure holding one fact (rule 13). */
static const char *s_caveat[2];
#ifdef HB_HOST_BUILD
extern const char *hb_app_mission_note(void);
#endif
static const char *s_wifi[2];
#ifdef HB_HOST_BUILD
extern const char *hb_app_wifi_scan_row(void);
extern const char *hb_caps_title(void);
extern const char *hb_caps_section_absent(void);
extern const char *hb_caps_section_refused(void);
extern size_t hb_caps_counts_line(char *out, size_t n);
extern size_t hb_app_wifi_view_cap(void);
extern const char *hb_caps_section_gated(void);
extern const char *hb_caps_section_needs(void);
extern const char *hb_ui_refusal_sentence(hb_result_t r);
/* Q830: the code the refusal page explained, and the sentence that code maps to. A record carrying both is a record a
 * check can hold the glass to: the page's sentence is chosen from the code, and if it is chosen from anything else the
 * two disagree on the frame. */
extern hb_result_t hb_ui_refusal_code(void);
/* The commit this binary was built from, generated by gen_build.py into the build's own header. */
#include "hb_build.h"
#endif
static const char *const *wifi_row(void) { s_wifi[0] = hb_app_wifi_scan_row(); s_wifi[1] = NULL; return s_wifi; }
#define W_WIFI wifi_row()
/* The networks page lists what the scan found, in the order the page names in its own words above the rows. The scene
 * used to expect the options page's Scan row, which this page is right not to draw, and before that the lab page's
 * expectation was the box's mode chip ("RX ONLY"): the sheet states the mode as a row and the consequence in the band,
 * so the chip was a string the product no longer drew anywhere and an accessor existed only to feed it. Both are gone
 * with this line: an expectation is a statement about the page a person reads. */
/* The sort word is drawn with the count behind it ("STRONGEST FIRST - 6 NETWORKS"), and E1 matches a whole label
 * (Q8), so the expectation is the label the page draws rather than the first two words of it.
 *
 * N9: this was the literal "STRONGEST FIRST - 6 NETWORKS", so the fixture that asks for thirty access points made the
 * page's own correct label - "STRONGEST FIRST - 24 OF 30" - read as a failure, and the gate that exists to read that
 * label could not run. The expectation is built now from the fixture's count and from the page's row cap, by the same
 * rule the page draws by (app_wifi.c: found above the cap says "S OF N", otherwise "N NETWORKS"). */
static const char *const *networks_expect(void)
{
    static char label[48];
    static const char *rows[2];
    const char *env = getenv("HB_FAKE_APS_N");
    const unsigned found = (env && *env) ? (unsigned)strtoul(env, NULL, 10) : 6u;
    const size_t cap = hb_app_wifi_view_cap();
    const unsigned shown = (found < cap) ? found : (unsigned)cap;
    if (found > shown) snprintf(label, sizeof label, "STRONGEST FIRST - %u OF %u", shown, found);
    else snprintf(label, sizeof label, "STRONGEST FIRST - %u NETWORK%s", shown, shown == 1 ? "" : "S");
    rows[0] = label;
    rows[1] = NULL;
    return rows;
}
/* The page's title is no longer guaranteed: a compact panel drops it (hb_app_panel), so the expectation is a
 * row the page always carries - the reading it exists to show. */
/* Q789: the sensors page's row label is the HAL's own, so the expectation reads the HAL - the page does not own the
 * word and neither does this file. A board whose sensor stub answers nothing has no row to expect, and the page says so
 * in its own note. */
static const char *s_sensor[2];
static const char *const *sensor_row(void)
{
    char label[24] = "", unit[8] = "";
    float v = 0;
    if (hb_hal_sensor_count() > 0 &&
        hb_hal_sensor_read(0, label, sizeof label, &v, unit, sizeof unit) == HB_OK && label[0]) {
        s_sensor[0] = label;
        s_sensor[1] = NULL;
        return s_sensor;
    }
    return NULL;
}
#define W_SENSORS sensor_row()

/* D10: the monitor page draws eight reading rows, and the sentence that counts them in hb_claims.h is checked here, on
 * the glass, rather than by counting calls in app_monitor.c - a count read off the source is a second reading of the
 * same file, not a measurement. A row added, removed or renamed moves this frame and the frame check names the label
 * that is gone. The REFRESH row is an action, not a reading, and is not in this list. */
static const char *const W_MONITOR[] = {
    "SoC temperature", "Internal RAM", "RAM free", "PSRAM free", "Storage used",
    "Uptime", "Radio", "Events dropped", NULL
};

// The recovery page carries the same three facts on every board whatever state
// it is in: which state, what that means, and what to do next. The frame name
// says which of the three it is.
/* Q789: the recovery page's three lines for each state, read from screen_recovery.c's own copy table. */
static const char *s_rec[4];
#ifdef HB_HOST_BUILD
extern const char *hb_screen_recovery_word(hb_boot_state_t st);
extern const char *hb_screen_recovery_meaning(hb_boot_state_t st);
extern const char *hb_screen_recovery_action(hb_boot_state_t st);
#endif
static const char *const *recovery_words(hb_boot_state_t st)
{
    s_rec[0] = hb_screen_recovery_word(st);
    s_rec[1] = hb_screen_recovery_meaning(st);
    s_rec[2] = hb_screen_recovery_action(st);
    s_rec[3] = NULL;
    return s_rec;
}
#define W_REC_VERIFIED recovery_words(HB_BOOT_VERIFIED)
#define W_REC_ABSENT   recovery_words(HB_BOOT_ABSENT)
#define W_REC_REFUSED  recovery_words(HB_BOOT_REFUSED)

/* Q233: the sentence each refusal page must show. E1 asserts it is on the frame, so a page that stops
 * drawing its reason fails the sweep instead of quietly rendering a bare REFUSED chip. */
/* Q789: the scenes carry their own refusal code, so the sentence a refusal frame must show is read from hb_ui by that
 * code rather than copied into a list here. */
static int scene_force(const char *name);

/* Q789: each refusal frame's sentence is the one hb_ui draws for that scene's own refusal code. */
static const char *s_ref[2];
static const char *const *refusal_words(const char *name)
{
    /* A scene's refusal code is the same number the page is handed through HB_FORCE_REFUSAL, and the codes are
     * negative enum values (HB_ERR_REGISTER is -10), so zero is the only "no code" this can see. */
    const int code = scene_force(name);
    if (code == 0) return NULL;
    s_ref[0] = hb_ui_refusal_sentence((hb_result_t)code);
    s_ref[1] = NULL;
    return s_ref;
}
#define W_REF_REGISTER  refusal_words("05-refuse-register")
#define W_REF_IMAGE     refusal_words("05-refuse-image")
#define W_REF_UNVERIFIED refusal_words("05-refuse-unverified")
#define W_REF_SCOPE     refusal_words("05-refuse-scope")
#define W_REF_TOKEN     refusal_words("05-refuse-token")
#define W_REF_PERM      refusal_words("05-refuse-perm")

/* Q612: how many objects a key or an encoder turn can reach on the page that is up. The group is global and holds
 * objects from pages that are hidden, and a hidden page's rows are not reachable (Q524 closed), so the count is the
 * members whose whole ancestor chain is visible. A page that hides content and has nothing here but the back control
 * is a page no input can scroll, whatever its manifest declares: the register list was one on every board.
 *
 * Open question before this becomes a gate, measured 2026-12-10: 02-wifi-lab reads 11 on the cardputer, the mission and
 * defense pages read 1 on the t-embed and 0 on the cardputer, and the register reads 0 on every board. Two of those are
 * expected (a page with no focusable row has only Back), and the mission reading 0 on the cardputer is not: its panel
 * adds itself to lv_group_get_default(), so either that is not hb_ui_group() on that board or the panel is not the
 * object the group holds. That is one check, not a guess, and the field is a measurement until it is settled. */
/* Q614: the chrome a press can land on. A back control that is drawn but not in the group is not one of the objects a
 * press reaches, and counting it made the reach rule compare two different populations - on the cardputer the back sits
 * in the status strip, is never in the group, and the rule demanded a second reachable object the page did not have. */
static int group_back_members(void)
{
    lv_group_t *g = hb_ui_group();
    if (!g) return 0;
    int n = 0;
    for (uint32_t i = 0; i < lv_group_get_obj_count(g); i++) {
        lv_obj_t *o = lv_group_get_obj_by_index(g, i);
        if (!hb_ui_is_back(o)) continue;
        bool vis = true;
        for (lv_obj_t *p = o; p; p = lv_obj_get_parent(p)) {
            if (lv_obj_has_flag(p, LV_OBJ_FLAG_HIDDEN)) { vis = false; break; }
        }
        if (vis) n++;
    }
    return n;
}

static int group_reachable(void)
{
    lv_group_t *g = hb_ui_group();
    if (!g) return 0;
    int n = 0;
    for (uint32_t i = 0; i < lv_group_get_obj_count(g); i++) {
        lv_obj_t *o = lv_group_get_obj_by_index(g, i);
        bool vis = true;
        for (lv_obj_t *p = o; p; p = lv_obj_get_parent(p)) {
            if (lv_obj_has_flag(p, LV_OBJ_FLAG_HIDDEN)) { vis = false; break; }
        }
        if (vis) n++;
    }
    return n;
}

/* Q612: what a press did, in the words the probe reports it in. A hash of every visible label's text is the page's
 * identity: the mission screen's counter changes when a press turns the page, and nothing else on that screen does. */
static uint32_t text_hash(uint32_t h, const char *t)
{
    for (; t && *t; t++) h = h * 31u + (uint8_t)*t;
    return h;
}

static uint32_t visible_text_hash(lv_obj_t *o, uint32_t h)
{
    if (!o || lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return h;
    if (lv_obj_check_type(o, &lv_label_class)) h = text_hash(h, lv_label_get_text(o));
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) h = visible_text_hash(lv_obj_get_child(o, i), h);
    return h;
}

/* Q789: the capabilities page's words come from screen_caps.c and the claim table, which own them. */
static const char *s_caps[4];
/* The capabilities page draws its title, then a counts line - and, when any row is refused, a REFUSED heading. No row
 * is refused any more (the offence strip took the last ones out of the build), so the heading is not drawn and this
 * expectation asked for a word the page does not print. It asks for the counts line now, from the same function the
 * page formats it with, so the two cannot disagree about a number either. */
static char s_caps_counts[96];
static const char *const *caps_list(void)
{
    hb_caps_counts_line(s_caps_counts, sizeof s_caps_counts);
    s_caps[0] = hb_caps_title();
    s_caps[1] = s_caps_counts;
    s_caps[2] = NULL;
    return s_caps;
}
static const char *const *caps_absent(void)
{
    /* C17 is the row this scene draws. Since the offence strip its code is absent from the build rather than refused
     * by the device, so the heading it sits under is the absent one - and the scene is named for what it draws. A
     * scene called "refused" that asserts NOT PRESENT was a name lying about its own subject: it proved a state no row
     * is in. If the REFUSED rendering ever needs a subject again, that is when a scene gets added for it. */
    const hb_claim_t *c = hb_claim_by_id("C17");
    s_caps[0] = c ? c->text : "";
    s_caps[1] = hb_caps_section_absent();
    s_caps[2] = hb_caps_section_needs();
    s_caps[3] = NULL;
    return s_caps;
}
static const char *const *caps_gated(void)
{
    const hb_claim_t *c = hb_claim_by_id("C31");
    s_caps[0] = c ? c->text : "";
    /* The decision word is not a label of its own on this page: it is the last word of the axes sentence, and the
     * section header the row sits under is not drawn for a page with one row. E1 matches a whole label now (Q8),
     * so the expectation is the sentence that carries the word, not the word - which only ever matched as a
     * substring of it. */
    s_caps[1] = "nothing observed  not confirmed decision: GATED";
    s_caps[2] = NULL;
    return s_caps;
}
#define W_CAPS_LIST caps_list()
#define W_CAPS_ABSENT caps_absent()
#define W_CAPS_GATED caps_gated()

/* The launcher draws four cards, and each card's name and line are the registry's own fields. The
 * expectation is therefore read out of the registry instead of copied here: a card that stops drawing
 * its app's line fails the sweep, and a rename in the registry cannot leave a stale copy of the string
 * in the checker (rule 13). Which four depends on the board - the launcher only draws apps the board
 * admits - so the list is the first four admitted, which is what the 01-launcher scene renders. The
 * page arithmetic (the section line, the count line, the footer's page number) is not here: those are
 * numbers the drive probe already reads back through hb_screen_home_*, and a copy of them here would
 * be a second structure holding the same fact. */
static const char *s_home_expect[10];
static const char *const *expect_home(void)
{
    /* How many cards the page holds is the panel's answer, not four: a 240x135 panel has room for two
     * rows of nothing, so its launcher draws two cards a page and asking it for four would fail it for
     * doing the right thing. The launcher publishes the number it drew, and this asks for that many. */
    size_t want = hb_screen_home_per_page();
    if (want < 1) want = 1;
    if (want > 4) want = 4;
    size_t n = 0, cards = 0;
    for (size_t i = 0; i < hb_app_count() && cards < want && n + 2 < sizeof s_home_expect / sizeof s_home_expect[0]; i++) {
        const hb_app_t *a = hb_app_at(i);
        if (!a || !hb_caps_app_available(a->id)) continue;
        /* Q884: the page holds one group, so the expectation is that group's cards - the first `want` apps in
         * registry order were the old flat page, and this asked a grouped page for cards it does not draw. */
        if ((unsigned)a->cat % 4u != (unsigned)hb_screen_home_page_cat()) continue;
        s_home_expect[n++] = a->name;
        if (a->summary) s_home_expect[n++] = a->summary;
        cards++;
    }
    s_home_expect[n] = NULL;
    return s_home_expect;
}

/* Q780: the half of a state's expectation that says what that state does not draw. Kept beside expect_for so the two
 * are chosen by the same condition and cannot describe different states. */
static const char *const *absent_for(const char *name, const char *app)
{
    if (name && (strstr(name, "mission-caveat") || strstr(name, "mission-counts") ||
                 strstr(name, "mission-record") || strstr(name, "mission-owner")))
        return NULL;
    if (!app || !app[0]) return NULL;
    if (!strcmp(app, "mission")) return mission_state_absent();
    return NULL;
}

static const char *const *expect_for(const char *name, const char *app)
{
    if (name) {
        if (!strcmp(name, "01-launcher")) return expect_home();
        if (strstr(name, "capabilities-absent")) return W_CAPS_ABSENT;
        if (strstr(name, "capabilities-gated")) return W_CAPS_GATED;
        if (strstr(name, "capabilities")) return W_CAPS_LIST;
        if (strstr(name, "recovery-verified")) return W_REC_VERIFIED;
        if (strstr(name, "recovery-absent")) return W_REC_ABSENT;
        if (strstr(name, "recovery-refused")) return W_REC_REFUSED;
        if (strstr(name, "refuse-register")) return W_REF_REGISTER;
        if (strstr(name, "refuse-image")) return W_REF_IMAGE;
        if (strstr(name, "refuse-unverified")) return W_REF_UNVERIFIED;
        if (strstr(name, "refuse-scope")) return W_REF_SCOPE;
        if (strstr(name, "refuse-token")) return W_REF_TOKEN;
        if (strstr(name, "refuse-perm")) return W_REF_PERM;
        if (!strcmp(name, "35-wifi-networks")) return networks_expect();
    }
    /* A surface behind an option row has its own contents: the Wi-Fi list is not the options page, and
     * asking it for the options page's rows is asking a page for something it is right not to draw. */
    if (name && strstr(name, "-results")) return NULL;
    if (name && strstr(name, "mission-caveat")) {
        s_caveat[0] = hb_app_mission_note();
        s_caveat[1] = NULL;
        return s_caveat;
    }
    if (name && strstr(name, "mission-counts")) return W_MISSION_COUNTS;
    if (name && strstr(name, "mission-record")) return W_MISSION_RECORD;
    if (name && strstr(name, "mission-owner"))  return W_MISSION_OWNER;
    if (!app || !app[0]) return NULL;
    /* 04-mission-state, 04-mission-center and the launcher-reached page are the first page: the state of the device. */
    if (!strcmp(app, "mission")) return mission_state_expect();
    if (!strcmp(app, "wifi")) return W_WIFI;
    if (!strcmp(app, "sensors")) return W_SENSORS;
    if (!strcmp(app, "monitor")) return W_MONITOR;
    return NULL;
}

/* Every frame is written here, and the directory is created rather than assumed:
 * on a machine where /tmp/hb-render did not exist, ./render exited 0 having
 * written nothing, the sweep's glob matched nothing, and it printed "0 frames, 0
 * failed" and exited 0. A clean run that checked nothing is the worst report a
 * harness can give (audit Q43). */
#define HB_OUT_DIR_DEFAULT "/tmp/hb-render"

/* The directory is the caller's when the caller names one (HB_OUT_DIR): a checker that renders a
 * frame and then reads the file beside it owns that directory, or it reads whatever the last
 * process left there. The shared default stays for the sweep, which writes every frame into it. */
static const char *out_dir(void)
{
    const char *d = getenv("HB_OUT_DIR");
    return (d && d[0]) ? d : HB_OUT_DIR_DEFAULT;
}

static int out_dir_ready(void)
{
    static int ready = -1;
    if (ready < 0) {
        if (mkdir(out_dir(), 0777) != 0 && errno != EEXIST) {
            fprintf(stderr, "cannot create %s: %s\n", out_dir(), strerror(errno));
            ready = 0;
        } else {
            ready = 1;   // the caller clears the manifest per board, not per process
        }
    }
    return ready == 1;
}

static void manifest_add(const char *name)
{
    char mpath[320];
    snprintf(mpath, sizeof(mpath), "%s/frames.txt", out_dir());
    FILE *m = fopen(mpath, "a");
    if (!m) return;
    fprintf(m, "%s\n", name);
    fclose(m);
    /* Q833: the directory says which head it was drawn from, in a file of its own rather than a line in the scene
     * manifest - a checker that reads frames.txt as a list of scenes must not find a head in it. A hand run against a
     * directory from an older commit told a confident truth about frames that were not this tree's, and nothing in the
     * directory said so; now the directory announces it and the checkers print it. */
    char hpath[320];
    snprintf(hpath, sizeof hpath, "%s/HEAD", out_dir());
    FILE *h = fopen(hpath, "w");
    if (!h) return;
    fprintf(h, "%s\n", HB_BUILD_COMMIT);
    /* Q833's tail: two facts, not one. The first line is the commit the BINARY was built from, which is what the
     * staleness guards want. The second is the tree the frames were drawn in, read from git at render time, with
     * whether that tree had uncommitted source - because the binary's commit is not the tree's while a change is
     * uncommitted, and comparing one to the other failed a gate's own frame directory on the first attempt. Three
     * outcomes follow from having both: same tree and clean, same tree and dirty (allowed locally, refused in CI), or
     * a different tree, which is evidence about another commit and refused everywhere. */
    {
        char head[64] = "";
        FILE *p = popen("git rev-parse --short=12 HEAD 2>/dev/null", "r");
        if (p != NULL) {
            if (fgets(head, sizeof head, p) == NULL) head[0] = 0;
            pclose(p);
        }
        const size_t n = strlen(head);
        if (n > 0 && head[n - 1] == '\n') head[n - 1] = 0;
        int dirty = 0;
        FILE *d = popen("git status --porcelain --untracked-files=no 2>/dev/null", "r");
        if (d != NULL) {
            char line[512];
            while (fgets(line, sizeof line, d) != NULL) { dirty = 1; break; }
            pclose(d);
        }
        fprintf(h, "tree %s%s\n", head[0] ? head : "unknown", dirty ? " dirty" : " clean");
        /* Item 46: the time is NOT stamped here. The renderer's process clock is the harness's fake one - it answered
         * 1970-01-01T14:07 for a frame drawn this morning - and a wrong timestamp is worse than none. The checker reads
         * the time from the file system, which is the one clock the harness does not own. */
    }
    fclose(h);
}

static int s_page_scroll;
/* Item 10: what kind of frame this is, said by the harness that built it rather than inferred by a checker from
 * the page name. Only an application page has something to go back to, and hb_ui_current_app() reports "home" for
 * pages drawn inside an application shell, so the page name cannot answer this. */
static const char *s_shell = "launcher";
static const char *s_recovery_fixture;

/* Q397: the page's own scroll region, chosen by what a scroll region is - an object whose content
 * is taller than the object. Neither "the first thing that scrolls" nor "the first with children"
 * works: a label reports LV_OBJ_FLAG_SCROLLABLE and scrolls nothing, and a card scrolls its own
 * small overflow. The page is the region with the most content below its own height. */
static lv_obj_t *s_scroller;
static int32_t s_scroller_overflow;

static void find_scrollers(lv_obj_t *o)
{
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) && (lv_obj_get_scroll_dir(o) & LV_DIR_VER)) {
        const uint32_t n = lv_obj_get_child_count(o);
        if (n > 0) {
            lv_area_t first, last;
            lv_obj_get_coords(lv_obj_get_child(o, 0), &first);
            lv_obj_get_coords(lv_obj_get_child(o, (int32_t)(n - 1)), &last);
            const int32_t overflow = last.y2 - first.y1 - (int32_t)lv_obj_get_height(o);
            if (overflow > s_scroller_overflow) { s_scroller_overflow = overflow; s_scroller = o; }
        }
    }
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) find_scrollers(lv_obj_get_child(o, (int32_t)i));
}

static lv_obj_t *find_scroller(lv_obj_t *root)
{
    s_scroller = NULL;
    s_scroller_overflow = 0;
    find_scrollers(root);
    return s_scroller;
}

/* Q397/the stale-binary rule: a frame that carries a commit hash proves the record, not the picture.
 * A binary built before the last edit renders the old picture and the record still names the new
 * commit, which is the defect this refuses: if any source the harness compiles is newer than the
 * binary, the frame is refused rather than written. The two times go into the record as built_at and
 * newest_src so a checker can hold the frame to them instead of trusting whoever rendered it. */
static void seed_trust(void);

static time_t s_built_at, s_newest_src;
static int s_dirty;

static void note_source(const char *dir)
{
    DIR *d = opendir(dir);
    if (d == NULL) return;
    struct dirent *e;
    char path[512];
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { note_source(path); continue; }
        const size_t n = strlen(e->d_name);
        if (n > 2 && strcmp(e->d_name + n - 2, ".c") == 0 && st.st_mtime > s_newest_src) {
            s_newest_src = st.st_mtime;
        }
    }
    closedir(d);
}


/* 11n/11o fixture: the mission page's trusted-key note needs a store that holds a key and a card
 * that records its fingerprint, and the harness could produce neither until the config stub could
 * hold a PEM. The key is synthetic and the frame record carries the fixture name. */
static void seed_trust(void)
{
    /* Q763, the provisioned fixture: the harness boots a board that trusts a key it was given, so the boot check can
     * reach a verdict instead of always answering "unmeasured". The key is the one host/tools/manifest_fixture.py
     * generated; the public half is read from the file the planter printed, the fingerprint is the one it printed
     * beside it, and the chain gets the record line so hb_trust counts the store as parsed and named rather than as a
     * store the chain has never heard of (Q620). Nothing here decides anything the gate would: hb_boot_trust_eval and
     * hb_manifest_verify both run for real, over bytes this file only placed. */
    {
        const char *pem_path = getenv("HB_FIXTURE_TRUST_PEM");
        const char *fp = getenv("HB_FIXTURE_TRUST_FP");
        const char *id = getenv("HB_FIXTURE_TRUST_ID");
        if (pem_path && pem_path[0] && fp && fp[0]) {
            char pem[4096];
            size_t n = 0;
            FILE *pf = fopen(pem_path, "rb");
            if (pf != NULL) {
                n = fread(pem, 1, sizeof pem - 1, pf);
                fclose(pf);
            }
            if (n > 0) {
                pem[n] = 0;
                char dir[256], path[384];
                mkdir(hb_hal_storage_root(), 0755);
                snprintf(dir, sizeof dir, "%s/cases", hb_hal_storage_root());
                mkdir(dir, 0755);
                snprintf(dir, sizeof dir, "%s/cases/case-1", hb_hal_storage_root());
                mkdir(dir, 0755);
                /* Q763: the record goes where chain_scan looks. It was written to cases/case-1/ while the scan reads
                 * cases/<id>/captures/, so the store parsed but the chain never found its own key, trust_decide answered
                 * something other than TRUSTED, and hb_trust_init cleared the PEM - which is why a seeded store still
                 * answered "this device holds no key to check it". */
                snprintf(dir, sizeof dir, "%s/cases/case-1/captures", hb_hal_storage_root());
                mkdir(dir, 0755);
                snprintf(path, sizeof path, "%s/trust-key-fixture-%s.txt", dir, fp);
                FILE *cf = fopen(path, "w");
                if (cf != NULL) { fprintf(cf, "fingerprint %s\n", fp); fclose(cf); }
                /* Q763: chain_scan reads the case id from the config store and answers "no card" when it is unset -
                 * not "empty chain". Without this line a seeded store was judged as a card that cannot be read, and
                 * hb_trust_init cleared the PEM, so every store-only reading collapsed to "this device holds no key". */
                hb_config_set_str("case", "case-1");
                hb_config_set_str("trust.pem", pem);
                hb_config_set_str("trust.fp", fp);
                hb_config_set_str("trust.id", id && id[0] ? id : "1");
                hb_trust_init();
                return;
            }
        }
    }
    const char *want = getenv("HB_TRUST_SEED");
    if (want == NULL) return;
    /* Q620 closed: the Dec 8 gap's fourth case, loss. The chain records a key and the store holds none, which is the state the mission
     * page's STATE block refuses. Writing an empty string into the config stub's fixed slot table is not the same as the
     * slot being absent, so the store is simply never written here. */
    if (strcmp(want, "lost") == 0) {
        char dir[256], path[384];
        mkdir(hb_hal_storage_root(), 0755);
        snprintf(dir, sizeof dir, "%s/cases", hb_hal_storage_root());
        mkdir(dir, 0755);
        snprintf(dir, sizeof dir, "%s/cases/case-1", hb_hal_storage_root());
        mkdir(dir, 0755);
        snprintf(dir, sizeof dir, "%s/cases/case-1/captures", hb_hal_storage_root());
        mkdir(dir, 0755);
        snprintf(path, sizeof path, "%s/trust-key-lost-%s.json", dir,
                 "9f2c4e1a7b3d5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8");
        FILE *lf = fopen(path, "w");
        if (lf != NULL) {
            fputs("fingerprint 9f2c4e1a7b3d5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8\n", lf);
            fclose(lf);
        }
        hb_config_set_str("case", "case-1");
        hb_trust_init();
        return;
    }
    if (strcmp(want, "trusted") != 0) return;
    char pem[640];
    int n = snprintf(pem, sizeof pem, "-----BEGIN PUBLIC KEY-----\n");
    for (int i = 0; i < 6; i++)
        n += snprintf(pem + n, sizeof pem - (size_t)n,
                      "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEA0Z3VS5JJcds3xfn/ygWq\n");
    snprintf(pem + n, sizeof pem - (size_t)n, "-----END PUBLIC KEY-----\n");
    char fp[HB_TRUST_FP_HEX + 1] = "";
    if (hb_trust_fingerprint_of(pem, fp) != HB_OK) return;
    hb_config_set_str("case", "case-1");
    hb_config_set_str("trust.pem", pem);
    hb_config_set_str("trust.fp", fp);
    hb_config_set_str("trust.id", "7");
    char dir[256], path[384];
    snprintf(dir, sizeof dir, "%s/cases", hb_hal_storage_root());
    mkdir(dir, 0755);
    snprintf(dir, sizeof dir, "%s/cases/case-1", hb_hal_storage_root());
    mkdir(dir, 0755);
    snprintf(dir, sizeof dir, "%s/cases/case-1/captures", hb_hal_storage_root());
    mkdir(dir, 0755);
    snprintf(path, sizeof path, "%s/trust-key-%s.txt", dir, fp);
    FILE *f = fopen(path, "w");
    /* Q620 closed: the chain record is read for a line that starts "fingerprint " and carries the fp (hb_trust.c:147-155), so a
     * file that says "trust on first use" is a record the chain counts but never matches - which is why a seeded frame
     * read "store corrupt": the store held a key the chain had never heard of. The line is the record. */
    if (f != NULL) { fprintf(f, "fingerprint %s\n", fp); fclose(f); }
    hb_trust_init();
}
static int check_binary_is_fresh(void)
{
    struct stat st;
    if (stat("/proc/self/exe", &st) == 0) s_built_at = st.st_mtime;
    note_source("../../components/qareen");
    note_source(".");
    /* The companion hole: a binary newer than every source but built from a tree that is not the commit
     * still renders a picture the commit does not contain. Refuse that too, unless a fixture render says
     * in so many words that it is from a working tree (the record then carries dirty:true). */
    FILE *g = popen("git -C ../.. status --porcelain 2>/dev/null", "r");
    if (g != NULL) {
        char line[512];
        while (fgets(line, sizeof(line), g) != NULL) {
            const size_t n = strlen(line);
            if (n > 3 && (strstr(line, ".c") != NULL || strstr(line, ".h") != NULL)) { s_dirty = 1; break; }
        }
        pclose(g);
    }
    if (s_dirty && getenv("HB_ALLOW_DIRTY") == NULL) {
        fprintf(stderr, "render: the tree has uncommitted source changes - this binary is not the commit it "
                        "would name; commit first, or set HB_ALLOW_DIRTY=1 to record dirty:true\n");
        return 0;
    }
    if (s_newest_src > s_built_at) {
        fprintf(stderr, "render: this binary is older than a source it compiles (built %ld, source %ld) - "
                        "run make render, or the frame will be the old picture under a new commit\n",
                (long)s_built_at, (long)s_newest_src);
        return 0;
    }
    return 1;
}

static void tree_walk(lv_obj_t *o, int depth)
{
    /* Q239 closed: the layout report says where the text is, not what the text is a child of, so the mission
     * page's one-row window could be seen in the frames and not located in the tree. HB_DUMP_TREE=1
     * prints the tree to stderr - stderr, so the report beside the frame stays valid JSON. */
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const char *txt = "";
    if (lv_obj_check_type(o, &lv_label_class)) txt = lv_label_get_text(o);
    fprintf(stderr, "%*s%s %d,%d-%d,%d h=%d kids=%u %s%.40s\n", depth * 2, "",
            lv_obj_check_type(o, &lv_label_class) ? "label" :
            (lv_obj_check_type(o, &lv_obj_class) ? "obj" : "other"),
            (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2, (int)lv_obj_get_height(o),
            (unsigned)lv_obj_get_child_count(o),
            lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) ? "[scroll]" : "", txt);
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE)) {
        fprintf(stderr, " [sy=%d dir=%d]", (int)lv_obj_get_scroll_y(o), (int)lv_obj_get_scroll_dir(o));
    }
    fprintf(stderr, "\n");
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) tree_walk(lv_obj_get_child(o, (int32_t)i), depth + 1);
}

/* Q283: the frame's budget, read once and used by both the record and the body-fits check. */
static int s_frame_bs, s_frame_bh, s_frame_ba, s_frame_bt, s_frame_bc;

/* Is the footer carrying a refusal? A frame whose page draws a refusal may log the line that says the same thing - the
 * rule is about a frame that logs something it does not show, and this frame shows it. The test is derived, not a list
 * of sentences kept here: the gate's own short names, plus the app's "held by <owner>" form. A list in the harness would
 * be a second source of truth for the words and would be wrong the first time a decision was added (item 9b). */
static bool footer_is_a_refusal(const char *foot)
{
    if (!foot || !foot[0]) return false;
    /* Three shapes, all the product's own: the gate's long sentence, which starts "refused: "; the wide form an app
     * writes, which starts the same way; and the short form, which is the gate's short name or "held by <owner>". */
    if (strncmp(foot, "refused: ", 9) == 0) return true;
    if (strncmp(foot, "held by ", 8) == 0) return true;
    for (int d = HB_GATE_REFUSED_REGISTER; d <= HB_GATE_REFUSED_UNRECORDED; d++)
        if (strcmp(foot, hb_gate_decision_short((hb_gate_decision_t)d)) == 0) return true;
    return false;
}

/* The BLE sheet does not use an appbox footer. Match the logged gate
 * decision to its own short text on a label inside the visible clip. */
static bool visible_refusal_label(lv_obj_t *o, const char *word, lv_area_t clip)
{
    if (!o || lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return false;
    lv_area_t own;
    lv_obj_get_coords(o, &own);
    if ((own.x1 >= clip.x1 && own.y1 >= clip.y1 && own.x2 <= clip.x2 && own.y2 <= clip.y2)
        && lv_obj_check_type(o, &lv_label_class) && !strcmp(lv_label_get_text(o), word))
        return true;
    if (own.x1 > clip.x1) clip.x1 = own.x1;
    if (own.y1 > clip.y1) clip.y1 = own.y1;
    if (own.x2 < clip.x2) clip.x2 = own.x2;
    if (own.y2 < clip.y2) clip.y2 = own.y2;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++)
        if (visible_refusal_label(lv_obj_get_child(o, (int32_t)i), word, clip)) return true;
    return false;
}

static bool ble_refusal_is_drawn(const char *scene, const hb_log_entry_t *entry)
{
    const char *prefix = "ble-lab refused: ";
    if (strcmp(scene, "app-ble") || strcmp(entry->tag, "radio") ||
        strncmp(entry->msg, prefix, strlen(prefix))) return false;
    for (int d = HB_GATE_REFUSED_REGISTER; d <= HB_GATE_REFUSED_UNRECORDED; d++) {
        const hb_gate_decision_t decision = (hb_gate_decision_t)d;
        if (!strcmp(entry->msg + strlen(prefix), hb_gate_decision_name(decision))) {
            const lv_area_t clip = {0, 0, W - 1, H - 1};
            return visible_refusal_label(lv_screen_active(), hb_gate_decision_short(decision), clip);
        }
    }
    return false;
}

/* Q833: the page's hidden content, on two surfaces, with the proof that separates them.
 *
 * The first counter asked the app body how much it hid and nothing else, so a page that is not an app page reported
 * zero however far its content ran past the panel. The second asked lv_obj_get_content_height() whether the content was
 * taller than the box - and that call's name promises the children's height while it returns the content AREA, height
 * minus padding, so the test was arithmetically incapable of firing and found nothing on the settings page, which
 * scrolls 1238 px inside a 75 px box. This function's name promises the children's height and returns the area; the
 * children's union is the only honest measure.
 *
 * So: every visible label, against the box it is actually clipped by - the nearest ancestor that scrolls vertically,
 * or the screen when there is none. Inside a region that scrolls, the label is not lost: the region is driven to its
 * end and the label is read again, so "reachable" is a measurement and not an assertion that the region scrolls.
 * Outside one there is nothing to drive, and the overflow is gone.
 *
 * The numbers are separate because the rule is two-part: page_hidden_scroll is overflow inside a region that scrolls
 * (a fact to declare, in host/tests/scroll_pages.txt, with this drive as its proof), and page_hidden_lost is overflow
 * nothing can bring back (a defect, whatever row owns it). */
static lv_obj_t *scroll_ancestor(lv_obj_t *o)
{
    for (lv_obj_t *p = lv_obj_get_parent(o); p != NULL; p = lv_obj_get_parent(p)) {
        if (lv_obj_has_flag(p, LV_OBJ_FLAG_SCROLLABLE) && (lv_obj_get_scroll_dir(p) & LV_DIR_VER)) return p;
    }
    return NULL;
}

/* The label whose text starts with a prefix, anywhere under this object. Used to bring a named sentence into view:
 * the version line sits at the foot of the settings sheet, and a frame of it needs the sheet scrolled to where that
 * line is, on a board whose panel height nobody wrote down here. */
static lv_obj_t *find_label_prefix(lv_obj_t *o, const char *prefix)
{
    if (o == NULL) return NULL;
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *t = lv_label_get_text(o);
        if (t != NULL && strncmp(t, prefix, strlen(prefix)) == 0) return o;
    }
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *hit = find_label_prefix(lv_obj_get_child(o, i), prefix);
        if (hit != NULL) return hit;
    }
    return NULL;
}

/* How far up the page has been scrolled, in the first ancestor that has travelled. The flags say what a region
 * could do; the offset says what it did, and a row above the window of a page that is 737 px down is a row the page
 * can travel back to. */
static int scrolled_ancestor_y(lv_obj_t *o)
{
    for (lv_obj_t *p = lv_obj_get_parent(o); p != NULL; p = lv_obj_get_parent(p)) {
        const int y = (int)lv_obj_get_scroll_y(p);
        if (y != 0) return y;
    }
    return 0;
}

static int shown_under(lv_obj_t *o, lv_obj_t *top)
{
    for (lv_obj_t *p = o; p != NULL; p = lv_obj_get_parent(p)) {
        if (lv_obj_has_flag(p, LV_OBJ_FLAG_HIDDEN)) return 0;
        if (p == top) break;
    }
    return 1;
}

/* Q833: the page's hidden content, on two surfaces, and the number is a DISTANCE the region travels - capped by the
 * content, not by what the widget says about itself.
 *
 * Five arithmetics died before this one, each a number that looked like a number until it was held to a drive:
 *
 *   lv_obj_get_content_height() is the content AREA - height minus padding - despite a name that promises the
 *     children's height, so "content taller than the box" could never be true, and the settings page that scrolls
 *     1238 px inside a 75 px box reported nothing hidden;
 *   the sum of per-label overflow is not a distance: two labels clipped by one window are counted twice, and a page
 *     whose children measure 1238 px reported 31937 px of reachable content;
 *   lv_obj_get_scroll_bottom() does not agree with what the widget travels: -1284 for a page that travels 1276, 4 for
 *     a row that travels 12, and an explicit layout update before reading it changes neither;
 *   a single drive sized by that answer therefore does not reach the end;
 *   and stepping until the region stops does not terminate at all - three 26 px rows on the settings page move 12 px on
 *     every drive and were still moving after 512 steps, because the extent LVGL allows is not the content the row
 *     holds (Q835).
 *
 * So the cap is the page's own fact: a region cannot travel further than its children measure. The region is stepped
 * until every label it clipped is inside its window, or until the travelled distance reaches that union - whichever
 * comes first - and a region that passes its union, or that has not reached its last label by then, is a named failure
 * rather than a number nobody can defend. The restore is absolute, because a delta is applied against a scroll the
 * layout may already have clamped. */
#define PH_MAX_LABELS 256
#define PH_MAX_REGIONS 32
#define PH_STEP 32
#define PH_MAX_STEPS 4096

typedef struct { lv_obj_t *lab; } ph_label_t;
typedef struct { lv_obj_t *reg; int32_t y0; lv_area_t win; int union_h; ph_label_t lab[PH_MAX_LABELS]; int n; } ph_region_t;

static ph_region_t s_ph[PH_MAX_REGIONS];
static int s_ph_n;
static int s_ph_lost, s_ph_reach, s_ph_unproved, s_ph_ceiling;

static int region_index(lv_obj_t *r)
{
    for (int i = 0; i < s_ph_n; i++) if (s_ph[i].reg == r) return i;
    if (s_ph_n >= PH_MAX_REGIONS) return -1;
    ph_region_t *p = &s_ph[s_ph_n];
    memset(p, 0, sizeof *p);
    p->reg = r;
    p->y0 = lv_obj_get_scroll_y(r);
    lv_obj_get_coords(r, &p->win);
    if (lv_obj_get_child_count(r) > 0) {
        lv_area_t u;
        lv_obj_get_coords(lv_obj_get_child(r, 0), &u);
        for (uint32_t i = 1; i < lv_obj_get_child_count(r); i++) {
            lv_area_t c;
            lv_obj_get_coords(lv_obj_get_child(r, (int32_t)i), &c);
            if (c.y1 < u.y1) u.y1 = c.y1;
            if (c.y2 > u.y2) u.y2 = c.y2;
        }
        p->union_h = (int)(u.y2 - u.y1);
    }
    return s_ph_n++;
}

static void ph_collect(lv_obj_t *o, lv_obj_t *top)
{
    if (o == NULL || !shown_under(o, top)) return;
    if (lv_obj_check_type(o, &lv_label_class)) {
        lv_area_t lb;
        lv_obj_get_coords(o, &lb);
        lv_obj_t *sc = scroll_ancestor(o);
        const int idx = region_index(sc ? sc : top);
        if (idx >= 0 && s_ph[idx].n < PH_MAX_LABELS && lb.y2 > s_ph[idx].win.y2) {
            s_ph[idx].lab[s_ph[idx].n].lab = o;
            s_ph[idx].n++;
        }
    }
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) ph_collect(lv_obj_get_child(o, (int32_t)i), top);
}

static int ph_still_cut(ph_region_t *p)
{
    lv_area_t win;
    lv_obj_get_coords(p->reg, &win);
    for (int k = 0; k < p->n; k++) {
        lv_area_t lb;
        lv_obj_get_coords(p->lab[k].lab, &lb);
        if (lb.y2 > win.y2) return 1;
    }
    return 0;
}

static void page_hidden_measure(lv_obj_t *top, int *lost, int *reach, int *unproved, int *ceiling)
{
    s_ph_n = 0;
    s_ph_lost = s_ph_reach = s_ph_unproved = s_ph_ceiling = 0;
    ph_collect(top, top);
    for (int i = 0; i < s_ph_n; i++) {
        ph_region_t *p = &s_ph[i];
        if (p->n == 0) continue;
        if (p->reg == top) {
            /* The screen does not scroll: what runs past it is gone and nothing travels. */
            for (int k = 0; k < p->n; k++) {
                lv_area_t lb;
                lv_obj_get_coords(p->lab[k].lab, &lb);
                if (lb.y2 > p->win.y2) s_ph_lost += (int)(lb.y2 - p->win.y2);
            }
            continue;
        }
        /* The end that matters is the last label this region clipped sitting inside its window. The children's union
         * is a second stop so a region that will not stop cannot run away, but it is not the end itself: a live trace
         * scrolls content it does not hold as direct children, and holding it to the union refused the monitor page. */
        int travelled = 0, steps = 0;
        const int cap = p->union_h > 0 ? p->union_h + PH_STEP : 4096;
        while (ph_still_cut(p) && travelled < cap) {
            const int32_t a = lv_obj_get_scroll_y(p->reg);
            lv_obj_scroll_by(p->reg, 0, -PH_STEP, LV_ANIM_OFF);
            lv_obj_update_layout(p->reg);
            const int32_t b = lv_obj_get_scroll_y(p->reg);
            const int32_t d = b - a;
            if (d == 0) break;          /* the region will not move: its end, whatever the labels say */
            travelled += (int)(d < 0 ? -d : d);
            if (++steps > PH_MAX_STEPS) break;
        }
        if (steps > PH_MAX_STEPS) s_ph_ceiling++;
        s_ph_reach += travelled;
        if (ph_still_cut(p)) {
            lv_area_t win2;
            lv_obj_get_coords(p->reg, &win2);
            for (int k = 0; k < p->n; k++) {
                lv_area_t lb;
                lv_obj_get_coords(p->lab[k].lab, &lb);
                if (lb.y2 > win2.y2) {
                    s_ph_lost += (int)(lb.y2 - win2.y2);
                    s_ph_unproved++;
                }
            }
        }
        lv_obj_scroll_to_y(p->reg, p->y0, LV_ANIM_OFF);
        lv_obj_update_layout(p->reg);
    }
    *lost = s_ph_lost;
    *reach = s_ph_reach;
    *unproved = s_ph_unproved;
    *ceiling = s_ph_ceiling;
}

static void plant_unscrollable(lv_obj_t *o)
{
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) plant_unscrollable(lv_obj_get_child(o, (int32_t)i));
}

static void dump(const char *name)
{
    /* A bar whose buttons do not fit is a render failure, not a second line that takes a row from the
     * record: hb_app_bar_check() measures it and names the board and both numbers, and this refuses to
     * write a frame for a page that cannot be drawn as designed. */
    /* The label check refused nothing while hb_app_row floored the value at half the row: the label lost
     * the space and the frame drew "Humi..." on a row where the pair fitted with room. With the floor at
     * one short token the list is empty across every board and every page, so a shortened label is a
     * failure now - the rule is a label that does not fit is a naming problem, and this is the render
     * saying so. */
    /* Q282 closed: a shed step with no item to shed is a bar built wrong - the fit would shed nothing at that step and
     * the cluster would overlap or the wrong thing would give way. The line about it is said once per step; this
     * refuses the frame, so the bar being wrong is a gate rather than a log nobody reads. */
    if (hb_strip_missing_steps()) {
        fprintf(stderr, "render: %s: %u shed step(s) have no item in the bar - refusing the frame\n",
                name, hb_strip_missing_steps());
        exit(3);
    }
    if (hb_app_label_overflow()) {
        fprintf(stderr, "render: %s: a row label does not fit - refusing the frame\n", name);
        exit(3);
    }
    /* The status bar draws two clusters into one row: the fit sheds until they fit, and this refuses a
     * frame where the right cluster starts inside the left one, because an overlap still renders and looks
     * like a tight fit. */
    if (hb_strip_overlap()) {
        fprintf(stderr, "render: %s: the status bar's right cluster overlaps the left one by %d px - refusing the frame\n",
                name, hb_strip_overlap());
        exit(3);
    }
    if (hb_app_bar_overflow()) {
        /* Q537: the number, not only the sentence. A refusal that names no width is a reader walking the layout
         * record to find out what the page was short by. */
        fprintf(stderr, "render: %s: the action bar does not fit - its buttons are %d px wider than the bar - refusing the frame\n",
                name, hb_app_bar_overflow());
        exit(3);
    }
    if (!out_dir_ready()) {
        fprintf(stderr, "refusing to render %s: no output directory\n", name);
        exit(2);
    }
    manifest_add(name);
    /* Q397: HB_SCROLL_PX moves the page's own scroll region before the frame is drawn, so a frame
     * can show the part of a page that sits below the fold. The region is named, not searched for:
     * labels report LV_OBJ_FLAG_SCROLLABLE, so a search scrolls a label and the picture does not
     * move. A page that cannot reach the offset is refused rather than drawn at the top wearing the
     * number it was asked for. What this proves is that the page can be at that offset and that the
     * rows are whole there; it does not prove a drag moves it. */
    s_page_scroll = 0;
    {
        const char *want = getenv("HB_SCROLL_PX");
        if (want != NULL && want[0]) {
            const int px = atoi(want);
            /* Q397: an app frame's region is the body the page was fitted into; a page frame's is
             * the page workspace. The body is named, the page is found by its overflow. */
            lv_obj_t *sc = hb_app_body_last();
            if (sc == NULL) sc = find_scroller(lv_screen_active());
            if (sc == NULL) {
                fprintf(stderr, "render: %s: asked for scroll %d and there is no page workspace - refusing the frame\n", name, px);
                exit(3);
            }
            lv_area_t before, after;
            lv_obj_t *probe = lv_obj_get_child_count(sc) > 0 ? lv_obj_get_child(sc, 0) : sc;
            lv_obj_get_coords(probe, &before);
            lv_obj_scroll_by(sc, 0, -px, LV_ANIM_OFF);
            lv_obj_update_layout(lv_screen_active());
            lv_obj_get_coords(probe, &after);
            /* Q397: a frame shows what a person sees once a drag has settled, so the same snap the
             * scroll-end event runs is applied here. Without it a frame would show an offset no
             * finger leaves the page at. */
            if (sc == hb_app_body_last()) hb_app_body_snap(sc);
            s_page_scroll = (int)lv_obj_get_scroll_y(sc);
            if (px > 0 && (s_page_scroll == 0 || after.y1 == before.y1)) {
                fprintf(stderr, "render: %s: asked for scroll %d, the region reports %d, and its first child did not move (y %d to %d) - refusing the frame\n",
                        name, px, s_page_scroll, (int)before.y1, (int)after.y1);
                exit(3);
            }
        }
        /* A named sentence brought into view, instead of an offset chosen per board: HB_SCROLL_TO=Qareen scrolls the
         * region that holds the label starting with that text until LVGL has the label inside its window. A pixel
         * offset was tried first and is wrong: lv_obj_scroll_by does not clamp against a range the region has not
         * computed, so a fixed 4000 px put the version line at y -3151, a state no finger reaches. Refused when there
         * is no such label, when the label is in no scrolling region, or when the region does not move. */
        const char *to = getenv("HB_SCROLL_TO");
        if (to != NULL && to[0]) {
            lv_obj_t *hit = find_label_prefix(lv_screen_active(), to);
            if (hit == NULL) {
                fprintf(stderr, "render: %s: asked to bring \"%s\" into view and no label starts with it - refusing the frame\n",
                        name, to);
                exit(3);
            }
            lv_obj_t *sc = scroll_ancestor(hit);
            if (sc == NULL) {
                fprintf(stderr, "render: %s: \"%s\" is in no scrolling region, so there is nothing to bring into view - refusing the frame\n",
                        name, to);
                exit(3);
            }
            lv_area_t b0, b1;
            lv_obj_get_coords(hit, &b0);
            lv_obj_scroll_to_view(hit, LV_ANIM_OFF);
            lv_obj_update_layout(lv_screen_active());
            lv_obj_get_coords(hit, &b1);
            s_page_scroll = (int)lv_obj_get_scroll_y(sc);
            if (b1.y1 == b0.y1) {
                fprintf(stderr, "render: %s: \"%s\" did not move when the region was asked to show it (y %d, scroll %d) - refusing the frame\n",
                        name, to, (int)b0.y1, s_page_scroll);
                exit(3);
            }
        }
    }
    // Reset, then force one refresh of the active screen, so the report and the
    // frame describe the same drawing: only the visible screen's boxes.
    hb_lay_reset();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);
    char path[256];
    snprintf(path, sizeof(path), "%s/%s.ppm", out_dir(), name);
    FILE *f = fopen(path, "wb");
    if (!f) { printf("cannot write %s\n", path); return; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        uint32_t p = s_fb[i];
        unsigned char rgb[3] = { (unsigned char)((p >> 16) & 0xFF),
                                 (unsigned char)((p >> 8) & 0xFF),
                                 (unsigned char)(p & 0xFF) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("wrote %s\n", path);

    // The layout report goes out beside the frame: every box, string and glyph
    // with its measured width, for the checker to assert against
    // (docs/LAYOUT.md section 5).
    snprintf(path, sizeof(path), "%s/%s.layout", out_dir(), name);
    FILE *j = fopen(path, "w");
    if (j) {
        uint16_t n = 0;
        const hb_lay_rect_t *r = hb_lay_all(&n);
        // Which page this is, and how tall the band that is allowed to run to the
        // edge is: the checker cannot tell a status bar from ink in the margin
        // without being told, and it was failing every app frame for it.
        /* Q236 closed: this dump used to read widget geometry while the tree could still be mid-layout, so
         * reading coordinates flushed the remaining widgets at a different point and the frames
         * changed only when something asked. One explicit flush before anything is measured makes the
         * dump a snapshot of a settled tree instead of a participant in laying it out. */
        lv_obj_update_layout(lv_screen_active());
        if (getenv("HB_DUMP_TREE")) tree_walk(lv_screen_active(), 0);
        /* Q235: the report says which board it is a frame of, so the checker can bind it to that board's
         * manifest instead of trusting whatever size the report happens to carry (Q237 closed). */
        const char *bid = hb_caps_active() ? hb_caps_active()->board : NULL;
        /* Q286 closed: the record carries the note the page says it lost, so a checker can hold the state to the frame
         * instead of trusting an instrumented build. Empty when the page lost nothing, never absent: a field a
         * checker may skip is a field that lies for free. */
        /* Q828: the commit a frame is evidence for is the commit its binary was built from, and the binary knows that
         * from the generated header. Reading it only from the environment meant every render that did not set
         * HB_COMMIT - the sweep sets it for none of its two hundred calls - wrote "unknown", and a frame that cannot
         * say which tree it came from is evidence for nothing. The environment still wins, for a build that is told. */
        const char *commit = getenv("HB_COMMIT");
        if (!commit || !commit[0]) commit = HB_BUILD_COMMIT;
        /* Q-frame rule: a frame is evidence for one commit and no other, so the commit is written into the
         * layout record and the file name, and check_frames.py refuses a frame that does not name the commit
         * under test. */
        /* Record trust and boot separately: a provisioned store does not prove the running image. */
        const char *device_state = "unknown";
        switch (hb_trust_state()) {
        case HB_TRUST_TRUSTED: device_state = "provisioned-fixture"; break;
        case HB_TRUST_UNPROVISIONED: device_state = "unprovisioned"; break;
        case HB_TRUST_LOST: device_state = "key-lost"; break;
        case HB_TRUST_CORRUPT: device_state = "store-corrupt"; break;
        case HB_TRUST_NO_CARD: device_state = "no-card"; break;
        }
#ifdef HB_HOST_CRYPTO
        const char *boot_state = hb_boot_state_name(hb_boot_trust_state(NULL, 0));
#else
        /* The plain render links an absent-manifest stub rather than a verifier. */
        const char *boot_state = "absent";
#endif
        fprintf(j, "{\"device_state\":\"%s\",\"boot_state\":\"%s\",", device_state, boot_state);
        /* A frame whose settings line reads a version the firmware never produced proves the sentence is drawn
         * whole and nothing about which version shipped. The record says so, so a reader cannot take it for more. */
        {
            const char *fv = getenv("HB_FAKE_VERSION");
            if (fv != NULL && fv[0]) {
                fprintf(j, "\"version_substituted\":\"");
                json_esc(j, fv);
                fprintf(j, "\",");
            }
        }
        if (s_recovery_fixture)
            fprintf(j, "\"recovery_fixture\":\"%s\",", s_recovery_fixture);
    fprintf(j, "\"commit\":\"%s\",\"board\":\"%s\",\"w\":%d,\"h\":%d,\"page\":\"%s\",\"shell\":\"%s\",\"note\":\"",
                commit, 
                bid ? bid : "", W, H, hb_ui_current_app()[0] ? hb_ui_current_app() : "home", s_shell);
        json_esc(j, hb_app_fit_note());
        fprintf(j, "\",\"note_drawn\":\"");
        json_esc(j, hb_status_bar_note_drawn());
        /* Q15's number: the sheet band's sentence as the page stored it, and the height of the row it reserved for it.
         * The rects below carry every drawn label with its box, so a checker can require the sentence to be drawn
         * inside the row it was given - a page that reserves the row and draws nothing fails there, and a page whose
         * sentence is drawn outside its row fails with both boxes in the message. */
        fprintf(j, "\",\"say_h\":%d,\"say\":\"", hb_sheet_say_row());
        json_esc(j, hb_sheet_say_note_text());
        {
            /* The row's top in page coordinates: the status bar is what the page's own boxes are measured under. */
            char drawn[160] = "";
            const int sy = hb_sheet_say_row();
            lv_obj_t *body = hb_sheet_body();
            if (sy > 0 && body) {
                /* The row is measured from the glass: it ends where the body starts and is sy tall, whatever the
                 * status bar's height happens to be on this board (the first version took its top from status_h and
                 * found nothing on a 320x240 panel, where the page's own origin sits 19 px down, not 35). */
                lv_area_t ba;
                lv_obj_get_coords(body, &ba);
                band_walk(lv_obj_get_parent(body), ba.y1 - sy, ba.y1 - 1, drawn, sizeof drawn);
            }
            fprintf(j, "\",\"say_drawn\":\"");
            json_esc(j, drawn);
        }
        fprintf(j, "\",\"built_at\":%ld,\"newest_src\":%ld,\"fixture\":%s,\"fixture_tag\":%s,\"dirty\":%s,\"scroll\":%d,"
                   "\"hidden\":%d,\"hidden_surface\":\"%s\",\"page_scroll\":%d,\"scroll_proves\":\"an offset, not a drag: the page can be at this "
                   "offset and its rows are whole there; it does not prove a drag moves it\",\"short\":%d,\"status_h\":%d,"
                   "\"continues\":%d,\"storage\":\"%s\",\"input\":\"%s\",",
                (long)s_built_at, (long)s_newest_src,
                hb_status_bar_tag_bound() ? "true" : "false",
                hb_status_bar_tag_shown() ? "true" : "false", s_dirty ? "true" : "false",
                /* The offset the page is actually drawn at. hb_app_scroll_px() is the application box's body and the
                 * sheet pages do not use it: a sheet page drawn at its end reported scroll 0, so the record said the
                 * page was at the top while the glass showed it 24 px down, and T13 called its first row "cut with
                 * nothing reaching it" on a page a person can scroll back to (cardputer 30-ble, 31-ble-stopped). */
                hb_sheet_page_up() ? hb_sheet_scroll_px() : hb_app_scroll_px(),
                /* The hidden measurement belongs to the body the harness last tracked, and with the lock page up that
                 * body is the page underneath it: lockset-entry reported 735 px of hidden content, which is the settings
                 * page's own scroll (32 rows, three drawn) measured under a lock screen that fits its panel. The frame is
                 * a frame of the lock page, so it says what the lock page hides - nothing - and the lock page's own
                 * overflow is still held by the geometry rules, which read its boxes on the glass. */
                hb_ui_lock_is_up() ? 0 : hb_app_hidden_px(),
                hb_ui_lock_is_up() ? "none" : hb_app_hidden_surface(), s_page_scroll,
                hb_app_short_px(), hb_ui_status_height(), hb_screen_boot_continues(),
                /* Q455: the device state the frame is a frame of. The strip's FAT tag is drawn from this fact, so a
                 * record that carries it can be held to the glass: absent storage and a FAT tag in the same frame is a
                 * page claiming a volume that is not there, and that is the claim the whole session after a failed
                 * mount has to keep. */
                hb_hal_storage_mounted() ? "mounted" : "absent",
                /* Q460 closed: the reader that drove the frame. A frame showing a typed character has to say it was typed
                 * through the keypad path, or the picture proves a field was set and not that a person could type. */
                hb_input_indev_kind());
        /* Q833: the page-wide measurement, beside the body's own number rather than instead of it - the body number is
         * what hidden_debt.txt's ceilings were counted in, and a new counter does not get to redefine an old one. */
        {
            int p_lost = 0, p_reach = 0, p_unproved = 0;
            /* The plant: an instrument that cannot go red is not an instrument, and this one answers "nothing is lost"
             * on every page rendered so far. HB_PLANT_NO_SCROLL clears every region's scrollable flag before the walk,
             * which is the defect shape the counter exists to catch - content past the box with nothing that can bring
             * it back. A run with it set must report page_hidden_lost > 0 or the counter is measuring itself. */
            if (getenv("HB_PLANT_NO_SCROLL")) plant_unscrollable(lv_screen_active());
            int p_ceiling = 0;
            page_hidden_measure(lv_screen_active(), &p_lost, &p_reach, &p_unproved, &p_ceiling);
            if (p_ceiling > 0) {
                fprintf(stderr, "render: %s: %d scroll region(s) travelled further than their own children measure - "
                        "the walk cannot say where the end is, so the frame is not evidence\n", name, p_ceiling);
                exit(3);
            }
            fprintf(j, "\"page_hidden_lost\":%d,\"page_hidden_scroll\":%d,\"page_hidden_unproved\":%d,", p_lost, p_reach, p_unproved);
        }
        /* The shell's chrome, by the flag rather than by the heights: a page that hid it and a page that never asked
         * for it can measure the same, and the difference is the state the audit's item 14 was about - the next page
         * inheriting it. Recorded on every frame so a checker reads the state and not a proxy for it. */
        fprintf(j, "\"chrome_hidden\":%d,", hb_ui_app_chrome_hidden() ? 1 : 0);
        fprintf(j, "\"chrome\":{\"top\":%d,\"bottom\":%d},\"n\":%u,\"rects\":[",
                hb_ui_status_height(), hb_ui_activity_height(), (unsigned)n);
        for (uint16_t i = 0; i < n; i++) {
            fprintf(j, "%s{\"what\":\"%s\",\"x1\":%d,\"y1\":%d,\"x2\":%d,\"y2\":%d,\"tw\":%d,\"k\":%u,\"tr\":%u,\"t\":\"",
                    i ? "," : "", r[i].what, (int)r[i].x1, (int)r[i].y1, (int)r[i].x2, (int)r[i].y2,
                    (int)r[i].text_w, (unsigned)r[i].kind, (unsigned)r[i].truncated);
            json_esc(j, r[i].text);
            fprintf(j, "\"}");
        }
        int tn = 0;
        {
        /* Q283: read once per frame. The record and the body-fits check asked the same question twice, which
         * is how a frame came to carry two answers - status_h 32 beside budget.status 0. */
        hb_ui_budget(&s_frame_bs, &s_frame_bh, &s_frame_ba, &s_frame_bt, &s_frame_bc);
        const int bs = s_frame_bs, bh = s_frame_bh, ba = s_frame_ba, bt = s_frame_bt, bc = s_frame_bc;
        /* Item 8: the panel's capacity in rows and the rows the body drew, so a checker compares the two
         * numbers instead of judging every page against a typed three. -1 is a frame that built no body. */
        /* Item 10: the action bar's cells, in their order, so a checker can hold "Back is the last cell" to the
         * frame instead of to a reader's eye. Empty on a page with no bar, never absent. */
        fprintf(j, "],\"bar\":[");
        for (int ci = 0, cn = hb_app_bar_cell_count(); ci < cn; ci++) {
            fprintf(j, "%s\"", ci ? "," : "");
            json_esc(j, hb_app_bar_cell(ci));
            fprintf(j, "\"");
        }
        /* Item 10: the on-glass back control, counted and placed, so "one Back, always visible" is a fact a
         * checker reads rather than a claim about a comment. */
        fprintf(j, "],\"cards\":[");
        for (int ci = 0, cn = hb_screen_home_card_count(); ci < cn; ci++) {
            fprintf(j, "%s{", ci ? "," : "");
            static const char *const kn[4] = { "card", "icon", "name", "line" };
            for (int k = 0, first = 1; k < 4; k++) {
                int a, b, c, d;
                if (!hb_screen_home_card_box(ci, k, &a, &b, &c, &d)) continue;
                fprintf(j, "%s\"%s\":[%d,%d,%d,%d]", first ? "" : ",", kn[k], a, b, c, d);
                first = 0;
            }
            fprintf(j, "}");
        }
        fprintf(j, "],\"back\":{\"count\":%d,\"in_group\":%d,\"where\":\"", hb_ui_back_controls(), group_back_members());
        json_esc(j, hb_ui_back_where());
        fprintf(j, "\",\"declared\":\"");
        json_esc(j, hb_ui_back_declared());
        fprintf(j, "\"},\"budget\":{\"status\":%d,\"header\":%d,\"actions\":%d,"
                   "\"activity\":%d,\"content\":%d},"
                   "\"rows\":{\"max\":%d,\"drawn\":%d,\"total\":%d,\"paragraph\":%s},"
                   /* Q612: how many objects on this page a key or an encoder turn can reach. A page that hides
                    * content or draws something pressable and has none of these is a page no input can operate,
                    * whatever its manifest declares - the register list was one, on every board, and nothing in the
                    * record said so. */
                   "\"group\":%d,\"texts\":[",
                bs, bh, ba, bt, bc, hb_app_rows_max(), hb_app_rows_drawn(), hb_app_rows_total(),
                hb_app_rows_paragraph() ? "true" : "false", group_reachable());
    }
        lv_area_t screen = { 0, 0, (lv_coord_t)(W - 1), (lv_coord_t)(H - 1) };
        lv_area_t screen_box;
        lv_obj_get_coords(lv_screen_active(), &screen_box);
        collect_texts(lv_screen_active(), j, &tn, 0, screen, 0, screen_box, lv_screen_active(), -1);
        fprintf(j, "],\"axes\":\"");
        json_esc(j, hb_ui_app_axes_want());
        /* Q629 (closed) retired with the box: the scope slot was the box's, and no page on the sheet carries one.
         * The field stays, empty on every page, so a reader of an older record sees the slot gone rather than
         * absent - and an empty slot is not a word nothing draws. */
        fprintf(j, "\",\"scope\":\"\"");
        /* The authority this frame was drawn under, as a field rather than only as drawn text: the source is the
         * claim that matters (a fixture key is not an operator's), and the scope is what that authority allowed.
         * null, not empty, when there was no token - absent and empty are different answers. */
        if (s_authority_source) {
            fprintf(j, ",\"authority\":{\"source\":\"");
            json_esc(j, s_authority_source);
            fprintf(j, "\",\"scope\":\"");
            json_esc(j, s_authority_scope);
            fprintf(j, "\"}");
        } else {
            fprintf(j, ",\"authority\":null");
        }
        /* The user key's state in the record: a press the harness makes has to be visible
         * somewhere a check can read it, or "pressable" is a claim about code no one ran. */
        fprintf(j, ",\"user_key\":%s", hb_hal_user_key_down() ? "true" : "false");
        {
            const hb_result_t rc = hb_ui_refusal_code();
            if (rc != HB_OK) {
                fprintf(j, ",\"refusal_code\":%d,\"refusal_expect\":\"", (int)rc);
                json_esc(j, hb_ui_refusal_sentence(rc));
                fprintf(j, "\"");
            }
        }
        fprintf(j, ",\"expect\":[");
        const char *const *want = expect_for(name, hb_ui_current_app());
        for (int i = 0; want && want[i]; i++) fprintf(j, "%s\"%s\"", i ? "," : "", want[i]);
        /* Q780: the strings this frame's state says are not drawn. A state's expectation that only lists what it
         * draws lets the other state's sentence appear beside it and still pass. */
        fprintf(j, "],\"expect_absent\":[");
        const char *const *not_want = absent_for(name, hb_ui_current_app());
        for (int i = 0; not_want && not_want[i]; i++) fprintf(j, "%s\"%s\"", i ? "," : "", not_want[i]);
        fprintf(j, "]}\n");
        fclose(j);
    }
    /* Q264 closed: the body is where the page's rows live, and a body that ends below the content region draws
     * them over whatever is under it. The panel around it is capped at the workspace height, so the panel's
     * own bottom still looks right - this is the measurement that sees the overflow. The gate, not a flag:
     * the frames it named are fixed by the panel dropping its title when the page is compact (hb_app_panel,
     * where every panel passes) and by the terminal's bar being small buttons instead of page-sized ones.
     * HB_BODY_FITS=0 turns the check off for one run, which is how the fix is proved in the other direction. */
    const char *bf = getenv("HB_BODY_FITS");
    if (!bf || strcmp(bf, "0")) {
        const int bs = s_frame_bs, bh = s_frame_bh, bc = s_frame_bc;
        const int pb = hb_app_body_bottom();
        hb_app_body_bottom_reset();
        /* The content region starts below the status bar and the page's header band, so its bottom is all
         * three added: comparing against status plus content alone reported every frame on a board with a
         * header as an overrun, which is the check answering a question adjacent to the one that matters.
         * And a page that drew a body must have a budget to judge it against: zeros are not a page that
         * fits, they are a check with nothing to compare, so they fail rather than pass. */
        if (pb >= 0 && bs + bh + bc <= 0) {
            fprintf(stderr, "render: %s: the content region is %d px - the budget was never applied\n", name,
                    bs + bh + bc);
            exit(4);
        }
        if (pb >= 0 && pb > bs + bh + bc) {
            fprintf(stderr, "render: %s: the body's bottom %d is past the content region's bottom %d\n",
                    name, pb, bs + bh + bc);
            exit(4);
        }
    }

    /* Q281: what this frame logged, printed beside it - and a frame that logged anything is a frame that was
     * hiding something, unless the frame is the log viewer, whose content is log lines. The ring is cleared
     * here so the next frame starts empty. */
    {
        const size_t lc = hb_log_count();
        for (size_t i = 0; i < lc; i++) {
            hb_log_entry_t e;
            if (!hb_log_get(i, &e)) continue;
            const char *lvl = e.lvl == HB_LOG_ERROR ? "error" : (e.lvl == HB_LOG_WARN ? "warn" : "info");
            printf("log %s %s %s: %s\n", name, lvl, e.tag, e.msg);
        }
        /* Which lines a frame is allowed to log: the product events the frame is about - an app starting, the
         * gate refusing a scoped app - and nothing else. Q283 removed the one line this gate used to count as
         * a debt (the budget read before it was applied), so there is no debt left to name. */
        if (strncmp(name, "app-logs", 8) != 0) {
            for (size_t i = 0; i < lc; i++) {
                hb_log_entry_t e;
                if (!hb_log_get(i, &e)) continue;
                /* Q708: the terminal scene's whole subject is a shell that ran a command, and the shell writes
                 * "run <name>" when it does. That line was invisible while every open under the card root failed -
                 * the frame was refused for the log WARN instead - and the first frame to log into a working volume
                 * was refused for the product line the frame exists to show. Allowed for that scene only, so a
                 * shell line anywhere else is still a frame hiding something. */
                const bool shell_is_the_subject = strncmp(name, "06-terminal", 11) == 0;
                /* A refusal the page draws in its footer is the frame's subject, whichever page logs it. */

                /* A page on the sheet idiom has no footer text: its refusal is the sentence in its band, recorded where
                 * the page draws it. Without this the wifi refusal frame was refused for the line that IS its subject. */
                const bool refusal_drawn = footer_is_a_refusal(hb_sheet_say_note_text());
                /* Q834: the settings page's refusal note is drawn from the same line it logs, so on that page the
                 * line IS the subject - a frame of the note that refused to draw because the note was written would be
                 * the rule eating its own evidence. Scoped to the two settings frames, so a settings line anywhere else
                 * is still a frame hiding something. */
                const bool settings_is_the_subject = strncmp(name, "07-settings", 11) == 0;
                const bool subject = !strcmp(e.tag, "app") || !strcmp(e.tag, "gate") ||
                                     ble_refusal_is_drawn(name, &e) ||
                                     (settings_is_the_subject && !strcmp(e.tag, "settings")) ||
                                     !strcmp(e.tag, "defense") || !strcmp(e.tag, "csi") ||
                                     (shell_is_the_subject && !strcmp(e.tag, "shell")) ||
                                     (refusal_drawn && (!strcmp(e.tag, "wifi") || !strcmp(e.tag, "radio")));
                if (subject) continue;
                fprintf(stderr, "render: %s logged %s %s: %s - a frame that logs is a frame hiding something\n",
                        name, e.tag, e.lvl == HB_LOG_ERROR ? "error" : "line", e.msg);
                exit(6);
            }
        }
        hb_log_clear();
    }

    // Each frame's report starts clean, so a later scene cannot inherit boxes
    // drawn by an earlier one.
    hb_lay_reset();
}

#include <unistd.h>
#include <sys/wait.h>

/* Q200/Q233: force is an hb_result_t the refusal page must draw. The six refusal frames were made by
 * hand with HB_FORCE_REFUSAL in the environment, which is not a scene, so nothing failed if one of those
 * pages stopped drawing. They are scenes now, each with the code that produces it. */
/* Press a comma-separated list of option rows on the appbox that is up, by the label a person reads. Two callers and
 * one implementation: the `app <id>` command presses rows to reach a surface, and a scene presses rows to reach a state
 * - the refused scan is a state that only exists after a press. A row that is not on the surface is a failure of the
 * fixture, named with the scene and the row, because a press that lands nowhere renders the state before it and reads
 * as the state after it. */
/* A converted page has no app box: its rows are the sheet's, and the press probe only knew how to find an option. So
 * every converted page's actions were unpressable in a frame - the states they produce had no picture, which is the
 * bar this work is held to. This finds a sheet row by the text of its first label and clicks it, the same way a person
 * presses the row: the row itself is the target, not the label. */
static lv_obj_t *find_sheet_row(lv_obj_t *o, const char *text, int depth)
{
    if (!o || depth > 8) return NULL;
    const uint32_t n = lv_obj_get_child_count(o);
    if (n > 0) {
        lv_obj_t *first = lv_obj_get_child(o, 0);
        if (first && lv_obj_check_type(first, &lv_label_class)) {
            const char *t = lv_label_get_text(first);
            if (t && !strcmp(t, text) && lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE)) return o;
        }
    }
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *hit = find_sheet_row(lv_obj_get_child(o, (int32_t)i), text, depth + 1);
        if (hit) return hit;
    }
    return NULL;
}

static void press_rows(const char *list, const char *who)
{
    char buf[96];
    snprintf(buf, sizeof buf, "%s", list);
    for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
        /* The page's rows, not the page's chrome: a container in a page's header is clickable and carries one label,
         * so a label match on the screen pressed a page's own state chip and the app closed. A row lives in the
         * sheet's body, and that is where the probe looks. The box's option list is gone with the box. */
        lv_obj_t *opt = find_sheet_row(hb_sheet_body() ? hb_sheet_body() : lv_screen_active(), tok, 0);
        if (!opt) {
            fprintf(stderr, "render: %s: the fixture row '%s' is not on this surface\n", who, tok);
            exit(3);
        }
        lv_obj_send_event(opt, LV_EVENT_CLICKED, NULL);
        settle(400);
    }
}

/* The last column names a state from the STATES table below instead of a page to open: docs/GATE-LINE.md's
 * "the three the harness cannot reach" are page states no scene could draw, and a state that no frame can show
 * is a state nobody has looked at. A scene that names one enters it, and the frame is what the page drew after. */
typedef struct { const char *name; const char *app; int settings; int intro; const char *caps; int force; const char *fixture; const char *knob; const char *press; const char *state; } scene_t;



/* A page with nothing in it is a page no check can see. app_logs, app_files, app_wifi and app_ble draw
 * their empty state in the sweep because the harness has no entries, no files and no radio, so the rules
 * that read a row's label have structure and nothing to look at - and a filename that eats its extension
 * is exactly the defect those rules exist to catch. The fixture is the harness's own, the same kind of
 * fixture as the SIM tag: the fake HAL is what the frame is a frame of, and the tag says so. */
static const char *app_fixture(const char *id)
{
    if (!id) return NULL;
    /* The Wi-Fi Lab shows its options first and the access point list behind the Results row, so the
     * fixture names the row to press: a frame of the options surface has no scan result on it, and the
     * point of the scene is the result. */
    /* Scan first, then the Results row. The list is built from the last scan, and a frame that opened the
     * list without one drew rows in some runs and an empty surface in others, depending on whether a timer
     * had fired: a scene that depends on that passes on a fast machine and fails on a slow one. */
    /* HB_WIFI_PRESS names the rows to press instead of the default pair, so a frame can be made of the state after
     * one press and no other: a refused scan is drawn in the footer and the Results press that follows would replace
     * it with the list's own line. */
    if (!strcmp(id, "wifi")) {
        setenv("HB_FAKE_APS", "1", 1);
        return getenv("HB_WIFI_PRESS") ? getenv("HB_WIFI_PRESS") : "Scan,Results";
    }
    if (!strcmp(id, "ble")) { setenv("HB_FAKE_BLE", "1", 1); return NULL; }
    /* A6: the tracker cases. The alert needs thirty minutes of sightings and the harness has no clock that runs that
     * long, so the scene seeds the history the heuristic would have received and the page draws it; HB_FAKE_TRACKER
     * carries which case, and the app reads it only under hb_hal_simulated(), so a device can never take that path. */
    if (!strcmp(id, "tracker")) {
        /* Nothing is set here on purpose. A bare `./render app tracker` is the quiet state - the scan runs, the
         * fixture has nothing in the air, and the page has to get "nothing broadcasting a tracker signature" right -
         * and the sweep's populated case names the alerting one through the environment. The first version set the
         * alert here, and the record ended up with two alert frames and no quiet one, which is the state the study
         * says the page must also get right. */
        return NULL;
    }
    if (!strcmp(id, "logs")) {
        hb_log_write(HB_LOG_INFO, "boot", "qareen 1.0.0 started on %s", "cardputer");
        hb_log_write(HB_LOG_INFO, "wifi", "scan started, 6 access points in range");
        hb_log_write(HB_LOG_WARN, "scope", "assessment scope expires in 12 minutes");
        hb_log_write(HB_LOG_ERROR, "storage", "write refused: the case directory is full");
        hb_log_write(HB_LOG_INFO, "evidence", "note recorded, fingerprint kept");
        return NULL;
    }
    if (!strcmp(id, "files")) {
        /* A filename the page cannot cut safely. The listing is drawn by a label whose box is narrower than the
         * name, so fit_name shortens it, and a shortening that counts bytes can end in the middle of a character.
         * The fixture puts a long Arabic name second, with files created after it, so the frame also shows whether
         * the entries behind it survived: a listing that stops at a name it cannot read loses them and says
         * nothing. Its own root, because a stale entry here is a row nothing asked for. */
        if (getenv("HB_FILES_UTF8")) {
            const char *uroot = "/tmp/hb-scene-utf8";
            setenv("HB_STORAGE_ROOT", uroot, 1);
            mkdir(uroot, 0700);
            DIR *ud = opendir(uroot);
            if (ud) {
                struct dirent *ue;
                char up[320];
                while ((ue = readdir(ud)) != NULL) {
                    if (!strcmp(ue->d_name, ".") || !strcmp(ue->d_name, "..")) continue;
                    snprintf(up, sizeof up, "%s/%s", uroot, ue->d_name);
                    remove(up);
                }
                closedir(ud);
            }
            static const char *const U[] = {
                "01-scope.txt", "\xd8\xaa\xd9\x82\xd8\xb1\xd9\x8a\xd8\xb1-\xd8\xa7\xd9\x84\xd8\xaa\xd9\x82\xd9\x8a\xd9\x8a\xd9\x85-\xd8\xa7\xd9\x84\xd8\xa3\xd9\x85\xd9\x86\xd9\x8a-2026-12-08.txt",
                "02-notes.txt", "03-log.txt",
            };
            for (size_t i = 0; i < sizeof U / sizeof U[0]; i++) {
                char up[320];
                snprintf(up, sizeof up, "%s/%s", uroot, U[i]);
                FILE *uf = fopen(up, "wb");
                if (!uf) continue;
                fputs("fixture\n", uf);
                fclose(uf);
            }
            return NULL;
        }
        static const char *const N[] = {
            "assessment-2026-12-08T0112.pcap", "case-0001-notes.txt", "handshake-lab.pcapng",
            "scope-token.json", "log-2026-12-08.txt",
        };
        /* Q303 closed: the page draws 14 rows and used to say nothing about the rest. A fixture of five files could
         * not tell a page that counts from a page that draws a constant, so the default is now more entries
         * than the page holds and the frame shows the count row. HB_FILES_FEW is the other direction: three
         * files, everything drawn, and the count row must be absent - the half that gets forgotten is the one
         * that would print "3 of 3" on a complete list. */
        const char *root = "/tmp/hb-scene-storage";
        setenv("HB_STORAGE_ROOT", root, 1);
        mkdir(root, 0700);
        char path[160];
        /* The directory is emptied, not just its known files removed: a stray entry from an earlier run - the log's
         * own `logs` directory is one, and the sweep and a hand render do not run the same scenes - made the page say
         * "14 of 26 shown" over a fixture of 25, and the count row is the thing this frame is here to measure. The
         * fixture owns the directory while it renders it, the same way the UTF-8 branch above does. */
        {
            DIR *cd = opendir(root);
            if (cd != NULL) {
                struct dirent *ce;
                char cp[320];
                while ((ce = readdir(cd)) != NULL) {
                    if (!strcmp(ce->d_name, ".") || !strcmp(ce->d_name, "..")) continue;
                    snprintf(cp, sizeof cp, "%s/%s", root, ce->d_name);
                    remove(cp);
                }
                closedir(cd);
            }
        }
        /* The directory is reused between frames and between modes: a file left by a longer run would be a row
         * nothing asked for, and every count on the page would be right about a directory nobody meant to render. */
        for (size_t i = 0; i < 25; i++) {
            if (i < sizeof N / sizeof N[0]) snprintf(path, sizeof path, "%s/%s", root, N[i]);
            else snprintf(path, sizeof path, "%s/evidence-%02u.bin", root, (unsigned)i);
            remove(path);
        }
        /* The nested fixture's folder outlives a run like the files do, and a leftover directory is one more
         * entry on every later frame - 26 in a directory of 25. */
        for (int i = 0; i < 20; i++) {
            snprintf(path, sizeof path, "/tmp/hb-scene-storage/case-0002-artifacts/finding-%02d.txt", i);
            remove(path);
        }
        rmdir("/tmp/hb-scene-storage/case-0002-artifacts");
        static const char *const FEWN[] = { "case-0001-notes.txt", "handshake-lab.pcapng", "scope-token.json" };
        const bool few = getenv("HB_FILES_FEW") != NULL;
        /* Q305 review: a flat directory cannot show that a count row belongs to the list under it. This mode is
         * the case the reviewer found by reading: three entries at the top, one of them a folder holding twenty,
         * so the page's own listing has nothing to say and the nested one has plenty. */
        const bool nest = getenv("HB_FILES_NEST") != NULL;
        if (nest) {
            const char *sub = "/tmp/hb-scene-storage/case-0002-artifacts";
            mkdir(sub, 0700);
            char p2[256];
            for (int i = 0; i < 20; i++) {
                snprintf(p2, sizeof p2, "%s/finding-%02d.txt", sub, i);
                FILE *f = fopen(p2, "wb");
                if (!f) continue;
                fputs("fixture\n", f);
                fclose(f);
            }
            for (size_t i = 0; i < 2; i++) {
                snprintf(path, sizeof path, "%s/%s", root, i ? "scope-token.json" : "case-0001-notes.txt");
                FILE *f = fopen(path, "wb");
                if (!f) continue;
                fputs("fixture\n", f);
                fclose(f);
            }
            return NULL;
        }
        const size_t nfiles = few ? 3 : 25;
        for (size_t i = 0; i < nfiles; i++) {
            if (few) snprintf(path, sizeof path, "%s/%s", root, FEWN[i]);
            else if (i < sizeof N / sizeof N[0]) snprintf(path, sizeof path, "%s/%s", root, N[i]);
            else snprintf(path, sizeof path, "%s/evidence-%02u.bin", root, (unsigned)i);
            FILE *f = fopen(path, "wb");
            if (!f) continue;
            fputs("fixture\n", f);
            fclose(f);
        }
        /* A20: an entry the walk cannot read. stat() follows a symlink, so a dangling one is an entry readdir hands
         * over and stat refuses - the exact state the page used to drop without a word, and the one a fixture of
         * readable files cannot reach. Off unless asked: it is one more entry, and every count on the default frame
         * is measured. */
        if (getenv("HB_FILES_UNREADABLE")) {
            snprintf(path, sizeof path, "%s/ghost-entry.pcap", root);
            remove(path);
            /* A card that refuses the link leaves the readable fixture, which is what the frame drew before the
             * knob existed: the check then fails on the missing count rather than on a fixture that did not build. */
            if (symlink("/tmp/hb-scene-storage/absent-entry.pcap", path) != 0) {
                HB_LOGI("files", "the fixture could not make the unreadable entry");
            }
        }
    }
    return NULL;
}

/* Q614: the page that saturates. The handoff the owner asked to see - the press scrolls until the body reaches its end
 * and only then moves the focus - cannot be shown on any page in the tree, because every real page hides hundreds of
 * pixels and no press budget reaches the bottom of one. So the harness builds the one page that can show it: three rows
 * in a body two rows high. The first press scrolls the body to its end, the second has nowhere to scroll and steps the
 * focus onto the row list, and both are on the probe's line.
 *
 * It is a harness fixture, labelled as one: no app builds this page, and the frame it writes says "HANDOFF" on the
 * panel so nobody reads it as a screen of the product. */
static void scene_handoff(lv_obj_t *parent)
{
    const int row = hb_app_row_h();
    /* Q626 closed: the body is the panel's own content area, measured after the panel is laid out. The panel spends
     * its title row and its padding inside the box the page gives it, so a body asked for three rows in a page that
     * has less put the body's bottom 5 px past the content region's bottom on the board with the least room - the
     * fixture drew outside the page it was on. Measured, the body is what the page can hold, the three rows overflow
     * it, and one press takes the body to its end: seq +24 on all five boards, the ring left on the body. */
    lv_obj_t *p = hb_app_panel(parent, "HANDOFF", (int16_t)(row * 3));
    lv_obj_update_layout(p);
    int body_h = (int)lv_obj_get_content_height(p);
    if (body_h <= 0) body_h = row;
    lv_obj_t *b = hb_app_body_h(p, (int16_t)body_h);
    hb_app_row(b, "Row one", "1", HB_C_TXT);
    hb_app_row(b, "Row two", "2", HB_C_TXT);
    hb_app_row(b, "Row three", "3", HB_C_TXT);
    hb_app_body_fit(b);
    hb_app_body_claim_focus();
}

/* Q617, fifth case: the page whose group holds nothing but the body. Every real page hands the ring to chrome when the
 * body runs out - that is the signal the owner named, and 04-mission-caveat measures it. The degenerate page is the one
 * with no chrome to hand it to, and the claim to test is the one no screen of the product can show: with nowhere for the
 * ring to go, does the page still move the body to its end and then say so, or does it read as frozen.
 *
 * A harness fixture, labelled as one: no app builds this page, and the panel says "BODY ONLY" on the frame. */

static void scene_body_only(lv_obj_t *parent)
{
    const int row = hb_app_row_h();
    /* The body is the whole page - that is the fixture: a group that holds nothing else. Its height is the panel's
     * content area, measured, for the reason the handoff fixture gives: the panel's title and padding come out of the
     * same box, and a body sized from the page instead of from the panel drew past the page's bottom. The five rows
     * overflow it and one press takes the body to its end: seq +24 on all five boards, and the group holds the body
     * alone (g=1), so "the ring is on the body" is a sentence this frame can carry. */
    lv_obj_t *p = hb_app_panel(parent, "BODY ONLY", (int16_t)(row * 3));
    lv_obj_update_layout(p);
    int body_h = (int)lv_obj_get_content_height(p);
    if (body_h <= 0) body_h = row;
    lv_obj_t *b = hb_app_body_h(p, (int16_t)body_h);
    hb_app_row(b, "Row one", "1", HB_C_TXT);
    hb_app_row(b, "Row two", "2", HB_C_TXT);
    hb_app_row(b, "Row three", "3", HB_C_TXT);
    hb_app_row(b, "Row four", "4", HB_C_TXT);
    hb_app_row(b, "Row five", "5", HB_C_TXT);
    hb_app_body_fit(b);
    lv_obj_update_layout(b);
    hb_app_body_claim_focus();
    /* The narrowing: every object the group holds that is not the body comes out, so the only thing a press can move is
     * the body and the only place the ring can be is on it or nowhere. */
    lv_group_t *g = hb_ui_group();
    if (g) {
        for (int i = lv_group_get_obj_count(g) - 1; i >= 0; i--) {
            lv_obj_t *o = lv_group_get_obj_by_index(g, i);
            if (o && o != b) lv_group_remove_obj(o);
        }
        lv_group_focus_obj(b);
    }
}

/* docs/GATE-LINE.md, "The three the harness cannot reach": items 13, 14 and 16 are each a page state no frame
 * could be a frame of, because this harness draws one page at a time and its task stub runs a worker to completion
 * before the page exists. A state nobody can draw is a state nobody has looked at, so this is the harness being told
 * to enter one: a row per state, the product's own path into it, and the sentence a person would be looking at.
 *
 * The row is the mechanism and it is deliberately not a switch per item. A fourth state is a row here, and the entry
 * is whatever drives the product into it - a row pressed, a page left, a crash the manager recorded. What it is not is
 * a framework: no order, no teardown, no state machine, and no page flag set by hand. None of these three sets a flag
 * the page reads, which is why a frame from here is a frame of a device in that state and not of the harness's idea of
 * it. What it cannot reach is a state that needs hardware to get into, and a state that cannot be entered honestly is
 * left unproven rather than faked. */
typedef struct {
    const char *name;        /* the scene's name, listed by `render scenes` */
    const char *kind;        /* the record's kind for the frame: an app page, or the launcher a page was left for */
    const char *on_device;   /* what a person is looking at when a device is in this state */
    void (*enter)(void);
} page_state_t;

/* The permissions the app declares, the same grant the `app` command makes: a frame of a page is a frame of a page
 * that was allowed to open, and a permission refusal is its own scene. */
static void frame_open_app(const char *id)
{
    const hb_app_t *a = hb_app_find(id);
    if (a && a->perms) hb_perm_grant(a->perms);
    hb_ui_open_app(id);
    settle(400);
}

/* Item 13: a scan running when the stop row is pressed. The BLE page starts its scan as it opens, and with the task
 * left in flight the worker is inside hb_hal_ble_scan - eight seconds on a board - so this is the instant between the
 * request and the worker's answer, which is the instant the page used to call "LAST SCAN n S" over a live scan. */
static void enter_ble_stopping(void)
{
    setenv("HB_TASK_INFLIGHT", "1", 1);
    app_fixture("ble");
    frame_open_app("ble");
    press_rows("STOP THE SCAN", "state-13-ble-scan-stopping");
    settle(200);
    printf("state ble-stopping|page=\"%s\"\n", hb_ui_current_app());
}

/* Item 14: a page drawn after one that hid the shell's chrome. Wi-Fi's page hides it in its view; a person who leaves
 * for the launcher without opening Results is the case the audit found, and what the launcher inherits is the state. */
static void enter_after_hidden_chrome(void)
{
    frame_open_app("wifi");
    const bool hidden_up = hb_ui_app_chrome_hidden();
    hb_ui_show_home();
    settle(400);
    printf("state after-hidden-chrome|chrome_hidden_with_page_up=%d|chrome_hidden_after_home=%d|back_declared=\"%s\"|page=\"%s\"\n",
           (int)hidden_up, (int)hb_ui_app_chrome_hidden(), hb_ui_back_declared(), hb_ui_current_app());
}

/* Item 16: a boot with a crash recorded, told to the manager the way a failed worker's exit hook tells it -
 * hb_app_note_crash, not a flag set here. Once: the restart was spent and the app is up, which is the state the page
 * called FAILED for the rest of the boot. Twice: both restarts spent and the app FAILED, which the page must still say
 * - that row is the control, because "never say FAILED" would otherwise pass the first one. */
static void enter_crash_restarted(void)
{
    frame_open_app("wifi");
    hb_app_note_crash("wifi");
    settle(800);
    printf("state crash-restarted|crashes=%u|app_state=%d\n", (unsigned)hb_app_crashes(), (int)hb_app_state("wifi"));
}

static void enter_crash_spent(void)
{
    frame_open_app("wifi");
    hb_app_note_crash("wifi");
    hb_app_note_crash("wifi");
    settle(800);
    printf("state crash-spent|crashes=%u|app_state=%d\n", (unsigned)hb_app_crashes(), (int)hb_app_state("wifi"));
}

static const page_state_t STATES[] = {
    { "ble-stopping",        "app",      "a BLE scan running after the stop row was pressed",        enter_ble_stopping },
    { "after-hidden-chrome", "launcher", "the launcher, after Wi-Fi's page hid the chrome and was left", enter_after_hidden_chrome },
    { "crash-restarted",     "app",      "Wi-Fi's page, one crash recorded and the app restarted",    enter_crash_restarted },
    { "crash-spent",         "app",      "Wi-Fi's page, both restarts spent and the app FAILED",      enter_crash_spent },
};

static const page_state_t *find_page_state(const char *name)
{
    if (!name) return NULL;
    for (size_t i = 0; i < sizeof STATES / sizeof STATES[0]; i++)
        if (!strcmp(STATES[i].name, name)) return &STATES[i];
    return NULL;
}

static const scene_t SCENES[] = {
    /* Q614: the saturating fixture page, first in the table so its line is easy to find. */
    { "90-body-handoff",  "\x01handoff", 0, 0, NULL },
    /* The two literals are concatenated on purpose: "\x01b" is a single hex escape (0x1b, ESC), because b is a hex digit,
     * so the tag byte was never 0x01 and this scene opened no page at all - it drew the home screen and the probe
     * reported the home screen's group. "\x01handoff" was safe only because h is not a hex digit. */
    { "91-body-only",     "\x01" "bodyonly", 0, 0, NULL },
    /* docs/GATE-LINE.md's three unreachable states and the control that keeps the third fix honest. A scene that names
     * a state enters it through the STATES table instead of opening a page, and the sweep renders it on every board
     * like any other scene - so a page that stops drawing its state is a changed frame, not a claim. */
    { "state-13-ble-scan-stopping",        NULL, 0, 0, NULL, 0, NULL, NULL, NULL, "ble-stopping" },
    { "state-14-page-after-hidden-chrome", NULL, 0, 0, NULL, 0, NULL, NULL, NULL, "after-hidden-chrome" },
    { "state-16-crash-restarted",          NULL, 0, 0, NULL, 0, NULL, NULL, NULL, "crash-restarted" },
    { "state-16-crash-spent",              NULL, 0, 0, NULL, 0, NULL, NULL, NULL, "crash-spent" },
    { "00-intro-1",       NULL,        0, 1, NULL },
    { "00-intro-2",       NULL,        0, 2, NULL },
    { "00-intro-3",       NULL,        0, 3, NULL },
    { "00-intro-4",       NULL,        0, 4, NULL },
    /* Q451 closed: the fail beat. The boot's fifth stage had no frame on any board because nothing off a device could
     * make a step fail, so the one screen that tells a person something is wrong had never been looked at. The
     * fixture names the step index that answers FAIL - 2 is STORAGE, the card that will not mount.
     * The stage-5 scene that used to sit above is gone: it forced stage 5 with nothing failed, which is a frame
     * the device cannot reach now that stage 5 is entered only when a probe returned FAIL, and it would render as a
     * duplicate of the ready frame. */
    { "00-intro-fail",    NULL,        0, 5, NULL, 0, "2" },
    { "01-launcher",      NULL,        0, 0, NULL },
    /* Q884: the launcher's pages are the app groups now (docs/DESIGN/launcher-groups.md), and until this the sweep had
     * only ever photographed page one - six of the seven pages a person actually uses had never been drawn on any
     * board. The harness names the page and the device has no such variable: it starts on page 0 and the turn is the
     * only thing that moves it. Seven scenes, one per page a full board can reach; a board with fewer groups draws the
     * pages it has and the rest of these frames are its own last page. */
    { "01-launcher-p2",   NULL,        0, 0, NULL, 0, NULL, "HB_HOME_PAGE=1" },
    { "01-launcher-p3",   NULL,        0, 0, NULL, 0, NULL, "HB_HOME_PAGE=2" },
    { "01-launcher-p4",   NULL,        0, 0, NULL, 0, NULL, "HB_HOME_PAGE=3" },
    { "01-launcher-p5",   NULL,        0, 0, NULL, 0, NULL, "HB_HOME_PAGE=4" },
    { "01-launcher-p6",   NULL,        0, 0, NULL, 0, NULL, "HB_HOME_PAGE=5" },
    { "01-launcher-p7",   NULL,        0, 0, NULL, 0, NULL, "HB_HOME_PAGE=6" },
    /* Q455: a page after the boot on a device whose storage never mounted. The band above can be forced to FAIL,
     * but the claim being tested is about the session that follows it: nothing after the boot may draw storage that
     * is not there. HB_NO_STORAGE is the harness's knob for that state and it stays on for the whole scene, so what
     * the frame shows is the session and not the dwell. This page is the one that carries its strip in the record -
     * the home page paints its tiles into a canvas and records no strings at all, which is a gap of its own. */
    { "07-settings-nostorage", NULL, 1, 0, NULL, 0, NULL, "HB_NO_STORAGE" },
    { "02-wifi-lab",      "wifi",      0, 0, NULL },
    /* Item 9b: the scan is refused because another app holds the radio, which is the state the footer's refusal exists
     * for. The hold and the press are both the harness's own fixtures, and the record says fixture:true. */
    { "02-wifi-refused",  "wifi",      0, 0, NULL, 0, NULL, "HB_HOLD_RADIO=defense:monitor,HB_FAKE_APS=1", "Scan" },
    { "03-defense-center","defense",   0, 0, NULL },
    { "04-mission-center","mission",   0, 0, NULL },
    /* The mission screen is five pages, and each one is a frame: a page nothing renders is a page whose overflow
     * nobody sees. The navigation is the title line ("STATE 1/5" ... "CAVEAT 5/5") and the page is named here by
     * the same harness knob a person's press moves, so a frame proves the page's content fits - the press that
     * reaches it is the driven proof, and it is not this. */
    { "04-mission-state", "mission",   0, 0, NULL, 0, NULL, "HB_MISSION_PAGE=0" },
    { "04-mission-counts","mission",   0, 0, NULL, 0, NULL, "HB_MISSION_PAGE=1" },
    { "04-mission-record","mission",   0, 0, NULL, 0, NULL, "HB_MISSION_PAGE=2" },
    { "04-mission-owner", "mission",   0, 0, NULL, 0, NULL, "HB_MISSION_PAGE=3" },
    { "04-mission-caveat","mission",   0, 0, NULL, 0, NULL, "HB_MISSION_PAGE=4" },
    /* Q590: the same page on a device that was provisioned on first use and has no owner yet - a trusted key and no
     * PIN. The line it must draw is the register's sentence, and this is the frame that proves it draws. */
    { "05-scope-denied",  "recon",     0, 0, NULL },
    { "06-terminal",      "terminal",  0, 0, NULL },
    /* Q460 closed: the terminal with a word typed into it, through the reader and the indev a device uses. HB_TYPE is the
     * keys a person would press, one per poll; the surface is the one the board's manifest declares. */
    /* Q722: the typed scene is the page on a board where a character can arrive. The commands scene is the same page on
     * a board where none can: the row that says what the board does instead of a field nothing can fill. Both are in the
     * set, so the sweep shows both shapes rather than one scene being skipped and the gap read as a pass. */
    { "06-terminal-typed","terminal",  0, 0, NULL, 0, NULL, "HB_TYPE=hello" },
    { "06-terminal-commands","terminal", 0, 0, NULL, 0, NULL, NULL },
    { "07-settings",      NULL,        1, 0, NULL },
    /* The settings sheet is longer than the shortest panel and its last line is the build's own version sentence -
     * the one fact a person reads off the glass, and the one line no frame showed. HB_SCROLL_TO brings that line into
     * view; HB_FAKE_VERSION substitutes a fixed string, because the real one contains the commit and a baseline
     * cannot hold a frame that changes with every commit. The record says the string was substituted. */
    { "07-settings-end",  NULL,        1, 0, NULL, 0, NULL, "HB_SCROLL_TO=Qareen,HB_FAKE_VERSION=0.6.1 (2504328)" },
    { "08-capabilities",  NULL,        0, 0, "list" },
    { "08-capabilities-absent", NULL, 0, 0, "C17" },
    { "08-capabilities-gated",   NULL, 0, 0, "C31" },
    { "10-csi-motion",    "csi",       0, 0, NULL },
    /* Recon's own page, which had no scene at all: every recon entry below is a refusal reason, so the page a scope
     * opens had never been drawn on any board. It takes a scope to open - the app declares needs_scope - so it is drawn
     * with the harness's fixture token and the frame says scope=fixture. */
    { "12-recon-scope",   "recon",     0, 0, NULL, 0, NULL, "HB_ARM=recon" },
    /* The pages that had no scene of their own: a converted page with no frame is a page the sweep cannot read. */
    { "13-ir",            "ir",        0, 0, NULL },
    { "14-logs",          "logs",      0, 0, NULL },
    { "15-sensors",       "sensors",   0, 0, NULL },
    { "16-monitor",       "monitor",   0, 0, NULL },
    /* The launcher page called "settings", which is not the settings screen (07-settings): this one is the app whose
     * bar opens it. Named for what it draws so the two do not read as one page in a sweep listing. */
    { "17-preferences",   "settings",  0, 0, NULL },
    /* Files: the states the page can be in are the walk's, not the page's - a truncated listing, a complete one, a
     * nested folder with its own count, names the face cannot draw, and a card that is not mounted. One scene each, so a
     * state that only exists on a card nobody has is still a frame. */
    /* The three pages that had no scene at all: every claim about "sixteen pages, every one with a frame" was nearly
     * true, and these are the three it was short by. The state each one opens in, plus the one press ble has that
     * changes the page. */
    /* The networks page: the app's second surface, reached by the Results row, and the page whose head had no state
     * word and whose footer carried a hint instead of a second cell. */
    { "35-wifi-networks", "wifi",      0, 0, NULL, 0, NULL, "HB_FAKE_APS=1", "Scan,Results" },
    { "30-ble",           "ble",       0, 0, NULL, 0, NULL, "HB_FAKE_APS=1" },
    { "31-ble-stopped",   "ble",       0, 0, NULL, 0, NULL, "HB_FAKE_APS=1", "STOP THE SCAN" },
    { "32-subghz",        "subghz",    0, 0, NULL },
    /* Page two of the same app, which was only ever opened by a hand-run fixture - which is why five arc findings sat
     * unread. A page nothing opens is a page nothing checks. */
    { "36-subghz-gauge",  "subghz",    0, 0, NULL, 0, NULL, "HB_SUBGHZ_GAUGE=1" },
    { "33-nfc",           "nfc",       0, 0, NULL },
    /* The page's one action pressed: the poll, and the state it lands in. */
    { "34-nfc-poll",      "nfc",       0, 0, NULL, 0, NULL, NULL, "POLL THE FIELD" },
    { "22-files",         "files",     0, 0, NULL, 0, NULL, "HB_SCENE_FIXTURE=1" },
    { "23-files-few",     "files",     0, 0, NULL, 0, NULL, "HB_SCENE_FIXTURE=1,HB_FILES_FEW=1" },
    { "24-files-nest",    "files",     0, 0, NULL, 0, NULL, "HB_SCENE_FIXTURE=1,HB_FILES_NEST=1" },
    { "25-files-utf8",    "files",     0, 0, NULL, 0, NULL, "HB_SCENE_FIXTURE=1,HB_FILES_UTF8=1" },
    { "26-files-nostorage","files",    0, 0, NULL, 0, NULL, "HB_NO_STORAGE" },
    /* The one action row on this page pressed in a frame: the listing's own refresh, after which the count row and the
     * entries have to be the same ones a fresh page draws. */
    { "29-files-refresh", "files",     0, 0, NULL, 0, NULL, "HB_SCENE_FIXTURE=1", "REFRESH" },
    /* The two presses that had a frame only from the app command, whose strip is drawn before the app's own state and
     * reads NO SCOPE on every page: these are the same states as scenes, where the strip is the one a person sees. */
    { "27-sensors-read",  "sensors",   0, 0, NULL, 0, NULL, NULL, "READ NOW" },
    { "28-monitor-refresh","monitor",  0, 0, NULL, 0, NULL, NULL, "REFRESH" },
    { "18-gpio",          "gpio",      0, 0, NULL },
    /* The page's other state: a board with a pin to claim. HB_FREE_PINS is the harness knob the HAL already carries for
     * this, and without a scene that sets it the Drive and Read rows are only ever drawn locked. */
    { "19-gpio-idle",     "gpio",      0, 0, NULL, 0, NULL, "HB_FREE_PINS=1" },
    /* And the states a press produces: a read, and a drive the gate refuses because the fixture token carries no
     * GPIO_DRIVE bit. A page whose actions have never been pressed in a frame is a page whose answers are untested. */
    { "20-gpio-read",     "gpio",      0, 0, NULL, 0, NULL, "HB_FREE_PINS=1", "READ" },
    { "21-gpio-refused",  "gpio",      0, 0, NULL, 0, NULL, "HB_FREE_PINS=1", "DRIVE" },
    /* One scene per refusal reason the gate can produce, in the order hb_gate.h lists them. */
    { "05-refuse-register",   "recon", 0, 0, NULL, -10 },
    { "05-refuse-image",      "recon", 0, 0, NULL, -11 },
    { "05-refuse-unverified", "recon", 0, 0, NULL, -12 },
    { "05-refuse-scope",      "recon", 0, 0, NULL, -6 },
    { "05-refuse-token",      "recon", 0, 0, NULL, -13 },
    { "05-refuse-perm",       "recon", 0, 0, NULL, -2 },
};
/* Q789: a scene's own refusal code, asked of the table rather than remembered in a second list. */
static int scene_force(const char *name)
{
    if (!name) return 0;
    for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++) {
        if (SCENES[i].name && strcmp(SCENES[i].name, name) == 0) return SCENES[i].force;
    }
    return 0;
}


// ---------------------------------------------------------------- checks
// Two assertions that catch the class of bug that shipped an invisible mark:
// a foreground colour too close to its background, and a pixel grid that only
// looks right at 1x. Both run without a display and without a device.

static double srgb_lin(double c)
{
    c /= 255.0;
    return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double luminance(uint32_t hex)
{
    double r = srgb_lin((double)((hex >> 16) & 0xFF));
    double g = srgb_lin((double)((hex >> 8) & 0xFF));
    double b = srgb_lin((double)(hex & 0xFF));
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

static double contrast(uint32_t a, uint32_t b)
{
    double la = luminance(a), lb = luminance(b);
    if (la < lb) { double t = la; la = lb; lb = t; }
    return (la + 0.05) / (lb + 0.05);
}

typedef struct { const char *name; uint32_t fg, bg; double min; int fails; } pair_t;

static int contrast_table(void)
{
    pair_t pairs[] = {
        { "ink on paper",        HB_C_TXT,    HB_C_BG, 4.5, 0 },
        { "dim on paper",        HB_C_TXT2,   HB_C_BG, 3.0, 0 },
        { "accent on paper",     HB_C_CYAN,   HB_C_BG, 4.5, 0 },
        { "alert on paper",      HB_C_WARN,   HB_C_BG, 3.0, 0 },
        { "ink on band",         HB_C_TXT,    HB_C_BG2, 4.5, 0 },
        { "dim on band",         HB_C_TXT2,   HB_C_BG2, 3.0, 0 },
        { "hairline on paper",   HB_C_LINE,   HB_C_BG, 1.2, 0 },   /* a rule, not text */
        { "mark edge on paper",  HB_C_CYAN,   HB_C_BG, 4.5, 0 },
    };
    int fails = 0;
    printf("contrast (WCAG ratio, threshold per role)\n");
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        double c = contrast(pairs[i].fg, pairs[i].bg);
        int ok = c >= pairs[i].min;
        if (!ok) fails++;
        printf("  %-20s %6.2f:1  min %4.2f  %s\n", pairs[i].name, c, pairs[i].min,
               ok ? "ok" : "FAIL");
    }
    return fails;
}

// The mark is two layers: a dark plate and a lime edge. Its visibility is
// carried by the edge, so the assertion is on the edge (above) plus the
// structure here: a mark whose accent layer is empty is a plate nobody can see,
// which is the bug that shipped once already (the shape was 0x101714 on paper
// 0x080B09, about three percent apart). The fill ratio is printed, not asserted.
static int mark_check(void)
{
    const hb_logo_t *lg = NULL;
    for (size_t i = 0; i < HB_LOGO_COUNT; i++)
        if (hb_logos[i].w == 32) lg = &hb_logos[i];
    if (!lg) { printf("  mark: no 32 grid FAIL\n"); return 1; }
    int shape = 0, accent = 0;
    for (int y = 0; y < lg->h; y++)
        for (int x = 0; x < lg->w; x++) {
            shape += (lg->shape[y] >> (lg->w - 1 - x)) & 1u;
            accent += (lg->accent[y] >> (lg->w - 1 - x)) & 1u;
        }
    int fails = 0;
    if (shape < 20) { printf("  mark: shape layer has %d pixels FAIL\n", shape); fails++; }
    if (accent < 4) { printf("  mark: accent layer has %d pixels, the edge is what makes it visible FAIL\n", accent); fails++; }
    if (!fails)
        printf("  mark: %d shape pixels, %d accent pixels, fill vs paper %.2f:1 (edge carries it) ok\n",
               shape, accent, contrast(HB_C_BG2, HB_C_BG));
    return fails;
}

// The mark as pixels, 1 char per pixel, doubled horizontally so the grid reads
// with square proportions in a terminal. A stroke that is two pixels wide or a
// gap that closed shows up here before it shows up on a panel.
static void mark_dump(void)
{
    const hb_logo_t *lg = NULL;
    for (size_t i = 0; i < HB_LOGO_COUNT; i++)
        if (hb_logos[i].w == 32) lg = &hb_logos[i];
    if (!lg) { printf("no 32 grid\n"); return; }
    printf("mark grid %ux%u, shape then accent\n", lg->w, lg->h);
    for (int y = 0; y < lg->h; y++) {
        char row[80];
        int k = 0;
        for (int x = 0; x < lg->w && k < 70; x++) {
            int sh = (lg->shape[y] >> (lg->w - 1 - x)) & 1u;
            int ac = (lg->accent[y] >> (lg->w - 1 - x)) & 1u;
            row[k++] = ac ? 'O' : sh ? '#' : '.';
            row[k++] = ac ? 'O' : sh ? '#' : '.';
        }
        row[k] = 0;
        printf("  %s\n", row);
    }
}

static void geo_table(void)
{
    const uint16_t P[][2] = { {240,135}, {170,320}, {320,240}, {480,320}, {800,480}, {1024,600} };
    for (size_t i = 0; i < sizeof(P)/sizeof(P[0]); i++) {
        hb_geo_out_t g;
        hb_geo(P[i][0], P[i][1], &g);
        printf("%4ux%-4u cls=%u m=%u rail=%u x0=%u avail=%u cols=%u cell_w=%u cell_min=%ux%u rows20=%u\n",
               P[i][0], P[i][1], g.cls, g.m, g.rail, g.x0, g.avail, g.cols, g.cell_w,
               g.cell_min_w, g.cell_min_h, hb_geo_rows(&g, 20));
    }
}

// How many timers LVGL is running. A second launch that adds one is the defect
// this harness can see and a screenshot cannot.
// Does any label under `root` show exactly `text`? Used by the row-format scene,
// which has to read back what the box put on screen rather than trust that it did.
static bool tree_has_text(lv_obj_t *root, const char *text)
{
    if (!root) return false;
    if (lv_obj_check_type(root, &lv_label_class)) {
        const char *t = lv_label_get_text(root);
        if (t && strcmp(t, text) == 0) return true;
    }
    const uint32_t n = lv_obj_get_child_count(root);
    for (uint32_t i = 0; i < n; i++)
        if (tree_has_text(lv_obj_get_child(root, i), text)) return true;
    return false;
}

static void dump_texts(lv_obj_t *root, int depth)
{
    if (!root) return;
    if (lv_obj_check_type(root, &lv_label_class)) {
        const char *t = lv_label_get_text(root);
        printf("%*s[label] '%s'\n", depth * 2, "", t ? t : "(null)");
    }
    const uint32_t n = lv_obj_get_child_count(root);
    for (uint32_t i = 0; i < n; i++) dump_texts(lv_obj_get_child(root, i), depth + 1);
}

static unsigned timer_count(void)
{
    unsigned n = 0;
    for (lv_timer_t *t = lv_timer_get_next(NULL); t; t = lv_timer_get_next(t)) n++;
    return n;
}



// A token the device's own verifier accepts, minted off the device by
// host/tools/hb-token-mint and installed through the same door an operator's file
// takes. The harness used to assemble a token body by hand with no signature and
// print it as installed; hb_token_verify refused it, correctly, so the ALLOW branch
// of every gated effect stayed untested and an unsigned blob was reported as a token.
// Nothing here signs anything: the private key never enters the harness.
static bool install_scope_token(const char *path)
{
    const hb_result_t r = hb_scope_install_token_file(path);
    printf("token|%s|file=%s\n", r == HB_OK ? "installed" : hb_scope_last_refusal(), path);
    /* The install writes the scope line the device writes when an operator loads a token. It is setup, not the page:
     * the ring is cleared here, before the app runs, so a frame is judged on the lines the page itself logs. The
     * product's own "app started" line comes after this and is untouched, and a page that logs a scope line of its
     * own still fails the gate - this clears the harness's, once, at the moment it writes it. */
    if (r == HB_OK) hb_log_clear();
    return r == HB_OK;
}

/* The first clickable object whose subtree carries this text: how the harness presses a row's own
 * button rather than calling the callback the button would have called. */
static lv_obj_t *find_clickable_with_text(lv_obj_t *o, const char *text)
{
    if (!o) return NULL;
    /* Deepest first: the button that owns the label is the one that carries the callback, and a
     * page that contains the same word higher up must not answer for it. */
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *r = find_clickable_with_text(lv_obj_get_child(o, (int32_t)i), text);
        if (r) return r;
    }
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE) && tree_has_text(o, text)) return o;
    return NULL;
}

/* Q407: the hold fixture holds a real lease, because the arbiter grants one. */
static hb_lease_t s_hold_lease;


/* The arrival, beat by beat, at the panel's real size: every frame is dumped and the
 * ink and accent pixels on the frame are counted, so a beat that draws the wrong rows
 * shows up as a count and not as a picture that looks about right. check_bootanim.py
 * compares these frames to the same beats built from the header in Python. */
static int proto_bootanim(const char *which)
{
    const bool cp = strncmp(which, "cp", 2) == 0;
    const hb_bootpic_t *pic = cp ? &hb_bootpic_cp : &hb_bootpic_td;
    const int panel_w = pic->x * 2 + pic->w;
    if (W != panel_w || H != pic->h) {
        printf("bootanim %s: panel %dx%d is not %dx%d, the picture's own box\n",
               which, W, H, panel_w, (int)pic->h);
        return 2;
    }
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_remove_style_all(scr);
    lv_screen_load(scr);
    lv_obj_set_style_bg_color(scr, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *o = hb_bootanim(scr, pic, HB_C_TXT, HB_C_CYAN);
    if (!o) {
        printf("bootanim %s: no object\n", which);
        return 1;
    }
    lv_obj_update_layout(scr);
    const uint32_t ic = lv_color_to_u32(hb_hex(HB_C_TXT)) & 0xFFFFFFu;
    const uint32_t ac = lv_color_to_u32(hb_hex(HB_C_CYAN)) & 0xFFFFFFu;
    int total = 0;
    for (int i = 0; i < hb_bootanim_beats(); i++) {
        const uint16_t ms = hb_bootanim_show(o, i);
        settle(ms + 20);
        char nm[48];
        snprintf(nm, sizeof nm, "bootanim-%s-%02d", which, i);
        dump(nm);
        int ink = 0, acc = 0, other = 0;
        for (int y = pic->y; y < pic->y + pic->h; y++) {
            for (int x = pic->x; x < pic->x + pic->w; x++) {
                const uint32_t v = s_fb[(size_t)y * (size_t)W + (size_t)x] & 0xFFFFFFu;
                if (v == ic) ink++;
                else if (v == ac) acc++;
                else if (v != (lv_color_to_u32(hb_hex(HB_C_BG)) & 0xFFFFFFu)) other++;
            }
        }
        printf("bootanim %s beat %02d %4u ms kind %u val %3u: ink %5d accent %4d other %d\n",
               which, i, (unsigned)ms, (unsigned)hb_anim_beats[i].kind,
               (unsigned)hb_anim_beats[i].val, ink, acc, other);
        total += ms;
    }
    printf("bootanim %s: %d beats, %d ms, picture %dx%d at (%d,%d)\n",
           which, hb_bootanim_beats(), total, (int)pic->w, (int)pic->h, pic->x, pic->y);
    return 0;
}

/* Inventory helpers: how many objects a subtree holds, how many of them a person can see, and what the page
 * on screen costs with the encoder's cycle beside it. */
static int count_objs(lv_obj_t *o)
{
    int n = 1;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) n += count_objs(lv_obj_get_child(o, i));
    return n;
}
static int count_visible(lv_obj_t *o, bool hidden_above)
{
    const bool hid = hidden_above || lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN);
    int n = hid ? 0 : 1;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) n += count_visible(lv_obj_get_child(o, i), hid);
    return n;
}
static void first_label(lv_obj_t *o, char *out, size_t n)
{
    if (lv_obj_check_type(o, &lv_label_class)) {
        snprintf(out, n, "%s", lv_label_get_text(o));
        return;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o) && out[0] == 0; i++)
        first_label(lv_obj_get_child(o, i), out, n);
}
static void page_cost(const char *what)
{
    lv_obj_t *sc = lv_screen_active();
    lv_group_t *g = hb_ui_group();
    printf("objcost %-18s screen %4d visible %4d group %2u\n", what, count_objs(sc), count_visible(sc, false),
           (unsigned)(g ? lv_group_get_obj_count(g) : 0));
    for (uint32_t i = 0; i < lv_obj_get_child_count(sc); i++) {
        lv_obj_t *c = lv_obj_get_child(sc, i);
        /* The first label under the child names it: a page's own heading, an app title, the lock prompt. */
        char name[48] = "";
        first_label(c, name, sizeof name);
        printf("  child %2u %-7s total %4d visible %4d  '%s'\n", (unsigned)i,
               lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN) ? "hidden" : "shown", count_objs(c), count_visible(c, false),
               name);
    }
}

static bool focus_visible(lv_obj_t *o);

/* Counts the click events the input path delivers to one object, so a probe can tell a widget that works from a
 * gesture that arrives. */
static void count_click_cb(lv_event_t *e)
{
    int *n = (int *)lv_event_get_user_data(e);
    if (n) (*n)++;
}

/* Q554 closed follow-up: every event an object receives, counted by name, plus the last one. A probe that counts one event
 * and reports zero while the action fires is worse than no probe. */
typedef struct {
    int clicked, pressed, short_clicked, long_pressed, released, key, focused, other;
    lv_event_code_t last;
} ev_census_t;

static const char *ev_name(lv_event_code_t c)
{
    switch (c) {
    case LV_EVENT_CLICKED: return "CLICKED";
    case LV_EVENT_PRESSED: return "PRESSED";
    case LV_EVENT_SHORT_CLICKED: return "SHORT_CLICKED";
    case LV_EVENT_LONG_PRESSED: return "LONG_PRESSED";
    case LV_EVENT_RELEASED: return "RELEASED";
    case LV_EVENT_KEY: return "KEY";
    case LV_EVENT_FOCUSED: return "FOCUSED";
    case LV_EVENT_DEFOCUSED: return "DEFOCUSED";
    case LV_EVENT_VALUE_CHANGED: return "VALUE_CHANGED";
    case LV_EVENT_READY: return "READY";
    case LV_EVENT_CANCEL: return "CANCEL";
    case LV_EVENT_PRESS_LOST: return "PRESS_LOST";
    default: return "another code";
    }
}

static void census_cb(lv_event_t *e)
{
    ev_census_t *c = (ev_census_t *)lv_event_get_user_data(e);
    if (!c) return;
    c->last = lv_event_get_code(e);
    switch (c->last) {
    case LV_EVENT_CLICKED: c->clicked++; break;
    case LV_EVENT_PRESSED: c->pressed++; break;
    case LV_EVENT_SHORT_CLICKED: c->short_clicked++; break;
    case LV_EVENT_LONG_PRESSED: c->long_pressed++; break;
    case LV_EVENT_RELEASED: c->released++; break;
    case LV_EVENT_KEY: c->key++; break;
    case LV_EVENT_FOCUSED: c->focused++; break;
    default: c->other++; break;
    }
}

static void dump_labels(lv_obj_t *o, int depth)
{
    if (!o || depth > 8) return;
    const char *cls = lv_obj_check_type(o, &lv_label_class) ? "label"
                    : lv_obj_check_type(o, &lv_button_class) ? "button" : "obj";
    char text[64] = "";
    if (lv_obj_check_type(o, &lv_label_class)) snprintf(text, sizeof text, " '%s'", lv_label_get_text(o));
    printf("  %*s%s%s%s%s\n", depth * 2, "", cls, text,
           lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE) ? " clickable" : "",
           focus_visible(o) ? "" : " (hidden)");
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) dump_labels(lv_obj_get_child(o, i), depth + 1);
}

/* Q482 closed's probe: the first label in the tree whose text carries a needle, so what is asserted is what the page
 * draws rather than a second copy of the rule. */
static const char *find_text_containing(lv_obj_t *o, const char *needle)
{
    if (!o) return NULL;
    if (lv_obj_check_type(o, &lv_label_class)) {
        const char *t = lv_label_get_text(o);
        if (t && strstr(t, needle)) return t;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        const char *r = find_text_containing(lv_obj_get_child(o, i), needle);
        if (r) return r;
    }
    return NULL;
}

/* The clickable object whose label carries a needle: the mission page's action bar is built by the toolkit, so the
 * press is delivered to the object the page drew, not to a handle the probe keeps. */
static lv_obj_t *find_labelled(lv_obj_t *o, const char *needle)
{
    if (!o) return NULL;
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE) && focus_visible(o) && find_text_containing(o, needle)) return o;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        lv_obj_t *r = find_labelled(lv_obj_get_child(o, i), needle);
        if (r) return r;
    }
    return NULL;
}

/* Q524 closed probe: what the input group holds, and whether a person can see it. A focused object whose
 * own chain to the screen carries LV_OBJ_FLAG_HIDDEN is a cursor on a page that is not up. */
static bool focus_visible(lv_obj_t *o)
{
    for (lv_obj_t *p = o; p; p = lv_obj_get_parent(p))
        if (lv_obj_has_flag(p, LV_OBJ_FLAG_HIDDEN)) return false;
    return true;
}

static void focus_report(const char *what, lv_obj_t *f)
{
    char text[96] = "(no child label: a tile draws its own)";
    lv_area_t a = { 0, 0, 0, 0 };
    if (!f) { printf("%s: nothing focused\n", what); return; }
    const uint32_t n = lv_obj_get_child_count(f);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *ch = lv_obj_get_child(f, i);
        if (lv_obj_check_type(ch, &lv_label_class)) {
            snprintf(text, sizeof text, "%s", lv_label_get_text(ch));
            break;
        }
    }
    lv_obj_get_coords(f, &a);
    printf("%s: '%s' at %d,%d..%d,%d visible=%s\n", what, text, (int)a.x1, (int)a.y1, (int)a.x2,
           (int)a.y2, focus_visible(f) ? "yes" : "NO");
}

/* Q579 closed: a frame is drawn for a device with its volume mounted, and the harness had none: hb_hal_host.c answers
 * "/storage" unless HB_STORAGE_ROOT says otherwise, and that path does not exist on a host, so every write a frame
 * made failed - including the log's open, whose warning line then made check_bars refuse 75 of 80 pages for "a frame
 * that logs". The harness gives itself a card now, one per process so two renders cannot share a log, and
 * HB_STORAGE_ROOT still wins where a check wants a particular volume or none at all (HB_STORAGE_FAIL=write is read
 * inside hb_hal_storage_root() and is unaffected). */
/* Q623 closed: this made one scratch volume per run and never removed it. Sixty-three thousand runs later /tmp held
 * 63474 subdirectories, the filesystem refused another (EMLINK, "Too many links"), and suites that have nothing to do
 * with the harness failed with "preparing /tmp/hb-auth-record-card failed" and "no temp root" - an environmental
 * failure that reads exactly like a code failure. The volume is removed at exit now, so a run leaves nothing behind. */
static char s_card_root[96];
/* Q708: the scene loop forks, and a child inherits both this string and the atexit handler that removes it - so the
 * first scene to exit deleted the volume the next scene was about to log into, and every later open under it failed
 * with ENOENT. The tree belongs to the process that made it. */
static pid_t s_card_owner;

static void remove_tree(const char *path)
{
    DIR *d = opendir(path);
    if (d != NULL) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            char child[256];
            snprintf(child, sizeof child, "%s/%s", path, e->d_name);
            remove_tree(child);
        }
        closedir(d);
    }
    remove(path);
}

static void remove_card_root(void)
{
    if (s_card_root[0] != 0 && getpid() == s_card_owner) remove_tree(s_card_root);
}

static void give_the_harness_a_volume(void)
{
    const char *set = getenv("HB_STORAGE_ROOT");
    if (set != NULL && set[0] != 0) return;
    snprintf(s_card_root, sizeof s_card_root, "/tmp/hb-render-card-%ld", (long)getpid());
    s_card_owner = getpid();
    mkdir(s_card_root, 0777);
    setenv("HB_STORAGE_ROOT", s_card_root, 1);
    atexit(remove_card_root);
}

/* A cheap whole-frame hash: two frames that hash the same are the same picture, which is how the lock case asks
 * "did anything get drawn over the lock screen" without an accessor that would exist only for the probe. */
static uint32_t fb_hash(void)
{
    const uint32_t *fb = hb_host_display_fb();
    uint32_t h = 2166136261u;
    for (long i = 0; i < (long)W * H; i++) { h ^= fb[i]; h *= 16777619u; }
    return h;
}

/* What an object in the input group says, for the order line: a button keeps its text in a child label, a launcher
 * tile in its own context, and the body of a page says nothing at all - which is how the line tells the three apart
 * without asking the page to describe itself. */
static const char *probe_obj_text(lv_obj_t *o)
{
    if (!o) return "";
    if (lv_obj_check_type(o, &lv_label_class)) return lv_label_get_text(o);
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (c && lv_obj_check_type(c, &lv_label_class)) return lv_label_get_text(c);
    }
    return "";
}

/* One member's text, as the order line carries it: at most cap-1 characters, and the line's own separator and newline
 * flattened to spaces so a member cannot end the entry it is in. The copy's bound sits here, with the copy it protects,
 * rather than in the writer below - the guard_order scan reads a bound that sits after a function's first effect as a
 * guard that runs too late, and in the writer the only effect is the fopen, so the two belong in different functions:
 * this one says what a member may contribute, the writer says what the line is. */
static void probe_obj_text_flat(lv_obj_t *o, char *dst, size_t cap)
{
    size_t k = 0;
    for (const char *c = probe_obj_text(o); *c && k < cap - 1; c++)
        dst[k++] = (*c == '|' || *c == '\n') ? ' ' : *c;
    dst[k] = 0;
}

/* The order the page actually assembled, in one line: the run's own question is which object a turn reaches first,
 * and a count of objects cannot answer it. Written beside the drive line, one entry per member. */
static void probe_group_line(const char *scene)
{
    lv_group_t *g = hb_ui_group();
    FILE *df = fopen("/tmp/hb-render/group.txt", "a");
    if (!df) return;
    if (!g) { fprintf(df, "group|scene=%s|members=0\n", scene); fclose(df); return; }
    const uint32_t n = lv_group_get_obj_count(g);
    lv_obj_t *body = hb_app_body_last();
    lv_obj_t *back = hb_ui_back_object();
    lv_obj_t *f = lv_group_get_focused(g);
    fprintf(df, "group|scene=%s|members=%u|focused_index=", scene, (unsigned)n);
    for (uint32_t i = 0; i < n; i++) if (lv_group_get_obj_by_index(g, i) == f) fprintf(df, "%u", (unsigned)i);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *o = lv_group_get_obj_by_index(g, i);
        char txt[24];
        probe_obj_text_flat(o, txt, sizeof txt);
        fprintf(df, "|[%u]%s%s%s", (unsigned)i, o == body ? "BODY:" : o == back ? "BACK:" : "",
                txt[0] ? txt : "-", o == f ? "*" : "");
    }
    fprintf(df, "\n");
    fclose(df);
}

/* One named step of a drive, as the stub's alphabet for the input this board actually has: a turn is a detent on a
 * rotary board and the NEXT or PREV key on a keypad one, because those are the two paths the product has and they are
 * different paths - the keypad's NEXT goes through the reader's scroll, page turn and focus order, the detent goes
 * through LVGL's group. A name this probe does not know answers 0, which the caller records rather than feeding a
 * space to the page. Any single character is itself, because typing a word is still typing. */
/* One step appended to the drive's key string, bounded here rather than at each call: the probe already writes a file
 * (the group line and the drive line), so a size comparison inside it reads to check_guard_order as a guard that runs
 * after the function's first effect. The bound belongs with the append it protects. */
/* The record of what was asked for: one name appended to the sequence's own line, comma separated, with "(?)" after a
 * name this probe could not translate. Bounded here, with the append, for the same reason as the key string above. */
static void drive_asked_append(char *dst, size_t cap, const char *name, size_t len, bool known)
{
    const size_t at = strlen(dst);
    if (at + len + 6 >= cap) return;
    /* The record is one line, and a raw step is a byte that may be a newline or the line's own separator: a key
     * string printed as-is split the drive line into fragments, so the first field of the record read ">". Anything
     * that cannot be printed becomes '_', and the step's name is what the reader gets from drive_step_name. */
    char safe[32];
    size_t n = len < sizeof safe - 1 ? len : sizeof safe - 1;
    for (size_t i = 0; i < n; i++) {
        const unsigned char c = (unsigned char)name[i];
        safe[i] = (c < 0x20 || c == '|' || c == 0x7f) ? '_' : (char)c;
    }
    safe[n] = 0;
    snprintf(dst + at, cap - at, "%s%s%s", at ? "," : "", safe, known ? "" : "(?)");
}

/* A step as a person reads it, for the record: the four named steps by name, anything else as itself when it can be
 * printed and as its hex when it cannot. */
static const char *drive_step_name(char c, char *buf, size_t cap)
{
    if (c == '>') return "detent";
    if (c == '<') return "detent-back";
    if (c == '\n' || c == '\r') return "enter";
    if (c == '\b') return "back";
    if (c == '\t') return "next";
    if ((unsigned char)c < 0x20 || c == '|') {
        snprintf(buf, cap, "0x%02x", (unsigned)(unsigned char)c);
        return buf;
    }
    snprintf(buf, cap, "%c", c);
    return buf;
}

static void drive_key_append(char *dst, size_t cap, char c)
{
    const size_t at = strlen(dst);
    if (at + 1 >= cap) return;
    dst[at] = c;
    dst[at + 1] = 0;
}

/* True when a token holds a letter, which is what makes it a name rather than a run of keys: "left" is a name this
 * probe may or may not know, and ">>>" is three detents. */
static bool has_letter(const char *name, size_t len)
{
    for (size_t i = 0; i < len; i++)
        if ((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= 'A' && name[i] <= 'Z')) return true;
    return false;
}

static char stub_step_for(const char *name, size_t len, bool enc_board)
{
    if (len == 4 && !strncmp(name, "next", 4))  return enc_board ? '>' : '\t';
    if (len == 4 && !strncmp(name, "prev", 4))  return enc_board ? '<' : '\001';
    if (len == 5 && !strncmp(name, "enter", 5)) return '\n';
    if (len == 4 && !strncmp(name, "back", 4))  return '\b';
    /* The arrows are the keypad board's own keys, and the only keys LVGL forwards to the focused object. A rotary
     * board has no arrow, so the step answers 0 and the record says left(?) rather than pretending: an input the board
     * does not have is named as absent, and the same rule holds for a footer that draws it. */
    if (len == 4 && !strncmp(name, "left", 4))  return enc_board ? 0 : '\002';
    if (len == 5 && !strncmp(name, "right", 5)) return enc_board ? 0 : '\003';
    if (len == 1) return name[0];
    return 0;
}

/* Q612/Q616: the driven proof, as a function so a page that is not a shell scene can be asked the same question.
 * HB_DRIVE=<n> presses a key n times through the indev the board's manifest declares - the stub's keys come from
 * HB_TYPE, where '\t' is HB_KEY_NEXT - and prints the page's own scroll offset, page identity and focus before and
 * after. A page that hides content and does not move under a press is a page whose content no input can reach, whatever
 * the manifest says. The app pages were outside this for the first day of its life: the probe lived in the shell scene
 * loop, so the fifty-three app rows the reach direction found had no line that could close them. */
/* The subject the page identity is taken over. An app that scrolls builds a body and the body is the page; a page
 * that draws itself - the sheet pages, the results pages - builds its rows into the content area and has no body at
 * all, so a hash of "the body" is a hash of nothing and the counter that exists to notice a page turn reads 0 on
 * exactly the pages it was built for. The content area is the same subject on both shapes: on a body page the body
 * is inside it, and the status strip's clock is outside it either way. */
static lv_obj_t *page_subject(void)
{
    lv_obj_t *b = hb_app_body_last();
    return b != NULL ? b : hb_ui_content();
}

/* Q703, the press-then-teardown case, built rather than driven. No drive length reaches the window between the press
 * and the deferred click: the async timer runs inside the same lv_timer_handler pass as the press event, so the case
 * has to be constructed. This is the construction - a second LV_EVENT_KEY callback registered after button_key_cb, on
 * the focused object, and then the KEY event sent to it. Callbacks run in registration order, so the press is accepted
 * first and the page dies second, and the deferred click then runs against a dead object. HB_DRIVE_KEYPRESS=1 sends
 * the same event with no teardown registered, which is the completing-press half of the same case. */
/* What the press was actually delivered to. The drive line says where the ring was (focus=, ring=) but not which
 * object the key event reached, so "focus=no ring=other and nothing moved" has two readings - the ring is on the app
 * body, or the press went nowhere - and they need different answers. This counts the KEY events and records the group
 * index of the object that took one, which is the only statement about delivery that comes from the event itself
 * rather than from where we think the focus is. */
static int s_key_owner = -1;
static unsigned s_key_events;

static void drive_key_watch_cb(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    s_key_events++;
    lv_group_t *g = hb_ui_group();
    if (g == NULL || o == NULL) return;
    const uint32_t n = lv_group_get_obj_count(g);
    for (uint32_t i = 0; i < n; i++)
        if (lv_group_get_obj_by_index(g, i) == o) { s_key_owner = (int)i; break; }
}

static int s_drive_target = -1;

/* Q828: the drive log is one of the run's outputs, and the run's output directory is HB_OUT_DIR - the directory the
 * gate runner hands every check for this tree. This was a fixed /tmp/hb-render, so the probe wrote one tree's presses
 * into a shared path while the check that reads them looked in the run's own directory and found nothing: repaint
 * printed "delivered=-1/-1 - the press never reached the input device" about presses it had never seen (CI at
 * 9ffc415a). The default keeps a bare run working without the runner. */
static FILE *drive_log_open(void)
{
    const char *dir = getenv("HB_OUT_DIR");
    char path[512];
    if (dir == NULL || dir[0] == '\0') {
        dir = "/tmp/hb-render";
    }
    snprintf(path, sizeof path, "%s/drive.txt", dir);
    return fopen(path, "a");
}
static void drive_teardown_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_show_home();
}

static void drive_probe(const char *scene)
{
    if (hb_ui_group() == NULL) {
        FILE *df = drive_log_open();
        if (df) {
            fprintf(df, "drive|scene=%s|board=%s|key=none|n=%s|before=0|after=0|what=nothing(no group)|scrolled=no|page=unknown|focus=no|focus_visible=no|g=0|fy=0|bodyh=-1\n",
                    scene, getenv("HB_BOARD") ? getenv("HB_BOARD") : "?", getenv("HB_DRIVE"));
            fclose(df);
        }
        return;
    }

    int n = atoi(getenv("HB_DRIVE"));
    /* Q616: which key the probe presses. '\t' is HB_KEY_NEXT, the stub's only navigation key, and NEXT is the one key
     * LVGL's keypad path takes for focus movement and never forwards to the focused object (indev/lv_indev.c:765). So a
     * page whose handler waits for a key has to be asked with a key that is actually delivered - '\n' is HB_KEY_PRESS -
     * or the line reports the page's silence as the page's defect. */
    /* Rule 27, second half: drive the input the board actually has. An encoder board has no NEXT key - its gesture is a
     * detent - and the probe's keypad key was consumed by the reader and reached nothing, so the t-embed read
     * idle=7 for seven presses that never arrived. '>' is one detent on the stub, and the line names which input it
     * used so nobody has to infer it from the board name. */
    char keys[64];
    char asked[96];
    keys[0] = 0;
    asked[0] = 0;
    const char *seqenv = getenv("HB_DRIVE_SEQ");
    const char *keytok = getenv("HB_DRIVE_KEY");
    /* The stub answers "this board has input" from HB_TYPE, so something has to be in it before the reader is created:
     * a provisional sequence goes in here and the translated one replaces it below. Without this the reader is never
     * made, and the line reads input=none delivered=0/n - a silence reported as the page's own. */
    if (seqenv) snprintf(keys, sizeof keys, "%s", seqenv);
    else for (int d = 0; d < n; d++) drive_key_append(keys, sizeof keys, '\t');
    setenv("HB_TYPE", keys, 1);
    hb_hal_input_init();
    /* Q703: the constructed press. The KEY event is what button_key_cb listens for; sending it here is the same call
     * lv_group_send_data makes (lv_group.c), on the same object, and the teardown callback below is registered after
     * button_key_cb so the page dies in the press's own dispatch. */
    const bool td = getenv("HB_DRIVE_TEARDOWN") != NULL;
    const bool kp = getenv("HB_DRIVE_KEYPRESS") != NULL;
    if ((td || kp) && hb_ui_group() != NULL) {
        /* One press, on an object that is a button with a handler on every page: the on-glass back control. The
         * focused object is a readout on the pages that carry a body, so a press sent there is a press on nothing -
         * which is the answer the first version of this probe gave, and it was the probe's mistake, not the guard's. */
        /* The page's exit is the last object in the cycle by construction (hb_actions_join_group moves it there), and it
         * is a button with a handler on every page that has one. */
        const uint32_t members = lv_group_get_obj_count(hb_ui_group());
        lv_obj_t *tgt = members > 1 ? lv_group_get_obj_by_index(hb_ui_group(), 1) : NULL;
        s_drive_target = members > 1 ? 1 : -1;
        if (tgt != NULL) {
            if (td) lv_obj_add_event_cb(tgt, drive_teardown_cb, LV_EVENT_KEY, NULL);
            uint32_t evkey = LV_KEY_ENTER;
            lv_obj_send_event(tgt, LV_EVENT_KEY, &evkey);
        }
    }
    hb_input_indev_init_for(hb_profile_by_id(getenv("HB_BOARD")));
    hb_input_indev_attach_group(hb_ui_group());
    /* The reader exists now, so it can say which input this board has: an encoder board has no NEXT key, a keypad board
     * has no detent. The steps are named and translated here, once, so one sequence can be asked of every board. */
    const char *inkind = hb_input_indev_kind();
    const bool enc_board = inkind && inkind[0] == 'e';
    keys[0] = 0;
    if (seqenv) {
        /* A gesture is not one key repeated: entering a PIN is a turn, a press, a turn, a press, and a probe that can
         * only repeat one key cannot ask whether the lock opens. HB_DRIVE_SEQ names the steps, comma separated: next,
         * prev, enter and back are names, and any other single character is itself. The step count becomes the press
         * count, so delivered=n/n is a question about this sequence rather than a number set somewhere else. */
        int steps = 0;
        for (const char *p = seqenv; *p; ) {
            const char *comma = strchr(p, ',');
            const size_t len = comma ? (size_t)(comma - p) : strlen(p);
            const char c = stub_step_for(p, len, enc_board);
            if (c) {
                drive_key_append(keys, sizeof keys, c);
                steps++;
            } else if (len > 1 && !has_letter(p, len)) {
                /* Not a name and not a word, so it is a run of characters and each of them is a step: a sequence
                 * written as raw keys - the lock's three detents are ">>>" - has to keep meaning what it meant before
                 * names existed. A token with a letter in it is a name this probe does not know, and it is recorded as
                 * name(?) rather than typed out one letter at a time. */
                for (size_t i = 0; i < len; i++) {
                    drive_key_append(keys, sizeof keys, p[i]);
                    steps++;
                    char nb[8];
                    const char *nm = drive_step_name(p[i], nb, sizeof nb);
                    drive_asked_append(asked, sizeof asked, nm, strlen(nm), true);
                }
            }
            /* The record names every step the caller asked for: a step that was delivered, a name this probe does
             * not know (with its (?)), and a single character. Only a raw run is already recorded character by
             * character above. */
            if (c || !(len > 1 && !has_letter(p, len)))
                drive_asked_append(asked, sizeof asked, p, len, c != 0);
            if (!comma) break;
            p = comma + 1;
        }
        if (steps > 0) n = steps;
    } else {
        /* One step repeated n times. HB_DRIVE_KEY names it, or is a single character; with no name the default is the
         * board's own forward step, a detent on a rotary board and the NEXT key on a keypad one. */
        char c = enc_board ? '>' : '\t';
        if (keytok) {
            const char named = stub_step_for(keytok, strlen(keytok), enc_board);
            c = named ? named : keytok[0];
        }
        for (int d = 0; d < n; d++) drive_key_append(keys, sizeof keys, c);
        snprintf(asked, sizeof asked, "%s x%d", keytok ? keytok : "next", n);
    }
    const char drive_key = keys[0] ? keys[0] : '\t';
    setenv("HB_TYPE", keys, 1);
    hb_hal_input_init();
    /* Watch every member for the KEY event, before anything is delivered. */
    {
        lv_group_t *g = hb_ui_group();
        const uint32_t n = g ? lv_group_get_obj_count(g) : 0;
        for (uint32_t i = 0; i < n; i++) {
            lv_obj_t *o = lv_group_get_obj_by_index(g, i);
            if (o) lv_obj_add_event_cb(o, drive_key_watch_cb, LV_EVENT_KEY, NULL);
        }
    }
    hb_input_indev_delivered_reset();
    /* A converted page's body is the sheet's, not hb_app_body_last(), so the probe reads both: without this it reported
     * maxoff 0 and what=nothing on a page whose body scrolls 208 px. */
    const int before = hb_app_scroll_px() + hb_sheet_scroll_px();
    lv_obj_t *f0 = lv_group_get_focused(hb_ui_group());
    /* Q614: where the focus was before the first press. A page that claims its body at build time and loses it again to
     * its own header reads the same as a page that never claimed it, unless the line says which. */
    const int fy0 = f0 ? (int)lv_obj_get_y(f0) : -1;
    /* The page's own body, not the whole screen: the status strip's clock and counters tick between the
     * two samples, and a hash that includes them says "the page changed" on every scene. */
    lv_obj_t *page_body = hb_app_body_last();
    lv_obj_t *page_subj = page_subject();
    const uint32_t h0 = page_subj ? visible_text_hash(page_subj, 0) : 0;
    /* Q617: what each press DID, not where the page ended up. A total offset cannot tell a stop from a slide - a page
     * that has reached its end and a page that ignores the key both read the same number - so the line keeps the
     * sequence: +N for a press that moved the body, "f" for a press that stepped the focus, and the count of presses that
     * did neither, which is a page with nothing left. The three are the whole handoff, and the aggregate hid all three. */
    char seq[192];
    int sl = 0, moved = 0, stepped = 0, seen = 0, turned = 0;
    /* The largest offset the body reached at any point: a group that wraps makes the offset at the end a mid-walk
     * number, so reachability is the maximum, not the last. */
    int max_off = 0;
    lv_obj_t *seen_f = lv_group_get_focused(hb_ui_group());
    /* Q613 closed: the page turn is a third thing a press can do, and without a symbol of its own it reads as idle - five page
     * turns and five presses that did nothing would print the same sequence, which is the collapse rule 26 is about. */
    uint32_t seen_h = page_subj ? visible_text_hash(page_subj, 0) : 0;
    seq[0] = 0;
    /* How many handler passes the drive gets. The default was tuned for a press that is one poll long;
     * a HOLD needs the press to survive 600 ms of tick time, which is more passes than a tap needs, so
     * HB_DRIVE_TICKS says how many (Q638). */
    const int ticks = getenv("HB_DRIVE_TICKS") ? atoi(getenv("HB_DRIVE_TICKS")) : (n * 12 + 40);
    for (int t = 0; t < ticks; t++) {
        lv_tick_inc(10);
        lv_timer_handler();
        const int o = hb_app_scroll_px() + hb_sheet_scroll_px();
        if (o > max_off) max_off = o;
        lv_obj_t *now_f = lv_group_get_focused(hb_ui_group());
        if (o != seen) {
            if (sl < (int)sizeof seq - 12) sl += snprintf(seq + sl, sizeof seq - sl, "%s%+d", sl ? "," : "", o - seen);
            seen = o;
            moved++;
        }
        if (now_f != seen_f) {
            if (sl < (int)sizeof seq - 12) sl += snprintf(seq + sl, sizeof seq - sl, "%sf", sl ? "," : "");
            seen_f = now_f;
            stepped++;
        }
        {
            lv_obj_t *now_b = page_subject();
            const uint32_t h = now_b ? visible_text_hash(now_b, 0) : 0;
            if (h != seen_h) {
                if (sl < (int)sizeof seq - 12) sl += snprintf(seq + sl, sizeof seq - sl, "%st", sl ? "," : "");
                seen_h = h;
                turned++;
            }
        }
    }
    const int idle = n - moved - stepped - turned;
    const int after = hb_app_scroll_px() + hb_sheet_scroll_px();
    lv_obj_t *f = lv_group_get_focused(hb_ui_group());
    /* Q616: the body captured before the presses is not guaranteed to be alive after them - a press that
     * rebuilds a page frees the body it was drawn into, and hashing that pointer is the probe dying on
     * freed memory (six of the eight scenes that failed this way). The page's identity after the presses
     * comes from whatever body the page has now, and a body that was destroyed and replaced is itself the
     * page turning. */
    lv_obj_t *pb1 = hb_app_body_last();
    lv_obj_t *subj1 = page_subject();
    const bool body_died = page_subj != NULL && !lv_obj_is_valid(page_subj);
    const uint32_t h1 = subj1 ? visible_text_hash(subj1, 0) : 0;
    /* Four outcomes, and "nothing happened" is the only failure: a press that leaves the page and a press
     * that does nothing are opposite results, and a line that reports only the offset calls them the same
     * thing. */
    const bool scrolled = after != before;
    const bool focus_moved = f != NULL && f != f0;
    bool focus_visible = false;
    if (f) {
        lv_area_t a, b;
        lv_obj_get_coords(f, &a);
        const int32_t body_h = pb1 ? (lv_obj_get_coords(pb1, &b), lv_area_get_height(&b)) : 0;
        focus_visible = a.y1 >= 0 && a.y2 <= (int32_t)lv_display_get_vertical_resolution(NULL) && body_h >= 0;
    }
    /* Q617: after the last press that moved the body, where is the ring? The signal that a body is finished is the ring
     * leaving it, so the line names the owner - body, back, or another object - and focus_visible already says whether
     * that owner is drawn where a person can see it. A ring that lands on nothing, or on something painted outside the
     * glass, is a page that reads as frozen however far the body scrolled. */
    const char *ring = "none";
    if (f && pb1 && f == pb1) ring = "body";
    else if (f && f == hb_ui_back_object()) ring = "back";
    else if (f) ring = "other";
    /* Where a page has no measured body there is no page identity to compare, and the status strip's
     * clock would answer "changed" on every scene: that is reported as unknown, not as a page turn. */
    /* Rule 27: was the press delivered at all? A short count is a silence, not a page with nothing left. */
    const int delivered = hb_input_indev_delivered();
    const bool measured = delivered >= n;
    const bool page_known = subj1 != NULL;
    const bool page_changed = page_known && (body_died || subj1 != page_subj || h1 != h0);
    const char *what = !measured ? "silence" : scrolled ? "scrolled" : page_changed ? "page" : focus_moved ? "focus"
                     : (page_known ? "nothing" : "nothing(no body)");
    /* A file, not stdout: a scene's stdout is not the harness's to write to, and a probe line that
     * lands nowhere is worse than no probe. One line per run, appended. */
    unsigned cs = 0, cd = 0;
    hb_button_click_counts(&cs, &cd);
    FILE *df = drive_log_open();
    if (df) {
        fprintf(df, "drive|scene=%s|board=%s|input=%s|delivered=%d/%d|key=%s|keys=%s|teardown=%s|tgt=%d|keyto=%d|keyev=%u|n=%d|fy0=%d|before=%d|after=%d|maxoff=%d|what=%s|scrolled=%s|page=%s|focus=%s|focus_visible=%s|g=%d|fy=%d|bodyh=%d|seq=%s|moved=%d|stepped=%d|turned=%d|idle=%d|ring=%s|clicks_sent=%u|clicks_dropped=%u\n",
                scene, getenv("HB_BOARD") ? getenv("HB_BOARD") : "?",
                inkind ? inkind : "none", delivered, n,
                drive_key == '\t' ? "next" : drive_key == '\n' ? "press" : drive_key == '\b' ? "back"
                : drive_key == '>' ? "detent" : drive_key == '<' ? "detent-back"
                : drive_key == '\001' ? "prev" : drive_key == '\002' ? "left" : drive_key == '\003' ? "right" : "char",
                asked, td ? "built" : kp ? "keypress" : "no", s_drive_target, s_key_owner, s_key_events, n, fy0, before, after, max_off, what,
                scrolled ? "yes" : "no", page_known ? (page_changed ? "yes" : "no") : "unknown",
                focus_moved ? "yes" : "no",
                focus_visible ? "yes" : "no",
                hb_ui_group() ? (int)lv_group_get_obj_count(hb_ui_group()) : 0,
                f ? (int)lv_obj_get_y(f) : -1,
                hb_app_body_last() ? (int)lv_obj_get_height(hb_app_body_last()) : -1,
                seq, moved, stepped, turned, idle, ring, cs, cd);
        fclose(df);
    }
    probe_group_line(scene);
}

/* The labels on a page whose text begins "refused", wherever they are in its tree: the note row sits inside the
 * management card inside the columns. */
static int settings_notes(lv_obj_t *o, int depth, bool all)
{
    if (!o || depth > 10) return 0;
    int n = 0;
    /* lv_label_get_text, not hb_tile_label: the tile accessor answers for the launcher's tiles and returns "" for every
     * other label, so a walk built on it counted 103 empty strings and reported the page as saying nothing. */
    const char *t = lv_obj_check_type(o, &lv_label_class) ? lv_label_get_text(o) : NULL;
    if (t && t[0] && (all || strncmp(t, "refused", 7) == 0)) { printf(all ? "label|%s\n" : "note|%s\n", t); n++; }
    uint32_t c = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < c; i++) n += settings_notes(lv_obj_get_child(o, (int32_t)i), depth + 1, all);
    return n;
}

/* HB_HOLD_RADIO=<owner>:<mode> takes the radio for this process, so a frame or a probe can reach a radio-busy state.
 * Called from main() before the command dispatch - appcall, settingscall and the hand-run commands all need it - and
 * again in a scene's own process, because a scene's knobs are set after the fork. It was moved into the scene child
 * alone when the capability landed, which silently took the hold away from appcall: the refused-scan case then read a
 * scan that had succeeded, and the footer looked broken when the precondition was. */
static void hold_radio_from_env(void)
{
    const char *hold = getenv("HB_HOLD_RADIO");
    if (!hold || !*hold) return;
    char who[32] = "";
    char what[16] = "";
    if (sscanf(hold, "%31[^:]:%15s", who, what) != 2) return;
    hb_radio_mode_t m = HB_RADIO_IDLE;
    for (int k = 0; k < HB_RADIO__COUNT; k++)
        if (strcmp(hb_radio_mode_name((hb_radio_mode_t)k), what) == 0) m = (hb_radio_mode_t)k;
    const hb_result_t r = hb_hal_radio_acquire(who, m, HB_EFFECT_RADIO_RX, 0, &s_hold_lease);
    printf("hold: %s holds the radio as %s (%d)\n", who, what, (int)r);
}

/* The sheet's rows, read the way a person reads them: a row's title is its first label and its value is the label
 * hb_sheet_row_value() answers. These replace the retired app box's accessors, which appcall used to read. */
static const char *sheet_row_title(lv_obj_t *r)
{
    if (!r) return NULL;
    for (uint32_t i = 0; i < lv_obj_get_child_count(r); i++) {
        lv_obj_t *c = lv_obj_get_child(r, (int32_t)i);
        if (c && lv_obj_check_type(c, &lv_label_class)) return lv_label_get_text(c);
    }
    return NULL;
}

static lv_obj_t *sheet_row_by_index(lv_obj_t *body, int want)
{
    for (int32_t i = 0, n = 0; i < (int32_t)lv_obj_get_child_count(body); i++) {
        lv_obj_t *r = lv_obj_get_child(body, i);
        if (!sheet_row_title(r)) continue;
        if (n++ == want) return r;
    }
    return NULL;
}

static const char *sheet_row_value_text(lv_obj_t *body, const char *title)
{
    for (int32_t i = 0; i < (int32_t)lv_obj_get_child_count(body); i++) {
        lv_obj_t *r = lv_obj_get_child(body, i);
        const char *t = sheet_row_title(r);
        if (!t || strcmp(t, title) != 0) continue;
        lv_obj_t *v = hb_sheet_row_value(r);
        return v ? lv_label_get_text(v) : "";
    }
    return "";
}

int main(int argc, char **argv)
{
    if (!check_binary_is_fresh()) return 3;
    seed_trust();
    /* Q393: a state the harness cannot produce is a branch no frame draws - third time today. HB_FORCE_BOOT_FAULT=1
     * sets the note the boot screen reads, so the READY row can be rendered and measured on every board. */
    if (getenv("HB_FORCE_BOOT_FAULT")) {
        hb_boot_fault_note("the settings store",
                           "the console PIN, the grants, the case identity and the record count", HB_ERR);
        hb_boot_fault_headline("SETTINGS LOST");
    }
    /* Q280: the real hb_sys.c and hb_time.c are compiled now, so the harness has to start
     * them the way a device does. TZ is pinned so the clock cannot come from this machine. */
    setenv("TZ", "UTC", 1);
    tzset();
    hb_time_init();
    /* The board this run draws is the one HB_BOARD names, and it is the board every page should report. The
     * harness never called hb_hal_init(), so the active profile was the safe one: the settings page said the
     * input model was "none" on an encoder board while the panel around it was the board's own size. */
    hb_profile_select(getenv("HB_BOARD"));
#ifdef HB_HOST_CRYPTO
    /* Q766/Q768: the page's gate asks hb_boot_trust_state(), which answers UNCHECKED until something runs the check - and
     * nothing in the render path ever did, so every gated effect was decided on a state the device had not computed. It
     * runs after the board is selected, because the manifest names a board and the check compares against the running
     * one: run before this line it compared every manifest against the safe profile and refused them as another device.
     */
    hb_boot_trust_check();
#endif
    hb_sys_init();
    hb_sys_tick();
    /* Q280/Q268: a frame of a synced device, for check_time_surfaces.py. The device learns this from
     * the network and the harness is told; the text comes from hb_sys_time_str(), so no tick is
     * needed and the 1 Hz throttle in hb_sys_tick() cannot swallow the state. */
    if (getenv("HB_CLOCK_SNTP")) {
        extern void qshim_set_sync_status(int);
        extern void hb_time_poll(bool);
        hb_time_poll(true);
        qshim_set_sync_status(2 /* SNTP_SYNC_STATUS_COMPLETED */);
        hb_time_poll(true);
    }
    if (argc > 1 && !strcmp(argv[1], "geo")) { geo_table(); return 0; }
    /* A2: the NFC page's words for a poll that never happened, so a check can read the sentence. The state
     * numbers are app_nfc.c's own; 6 is NO_RADIO, the state this app is in when the radio could not be taken. */
    /* A14/N8: a hop the radio refused must not move the page's channel. `hop <start> <refuse>` runs the app's own
     * hop_channel() - the line that asks the radio - and prints the channel it held before, the channel the region
     * would move to, and the channel it holds afterwards, so a check can assert both answers against the target it
     * expected rather than only "different". */
    /* A18/N8: the boot self-test's radio step, run as the step. `bootradio <hold> <holder>` takes the radio in an
     * app's name when asked and then runs probe_step(3), printing 1 for OK and 0 for anything else - so a check can
     * assert that holding the radio is not evidence of having one, and the "no radio" state comes from HB_NO_RADIO
     * in the environment rather than from an argument. */
    if (argc > 3 && !strcmp(argv[1], "bootradio")) {
        extern int hb_boot_radio_step_test(int hold, const char *holder);
        printf("ok=%d\n", hb_boot_radio_step_test(atoi(argv[2]), argv[3]));
        return 0;
    }
    if (argc > 3 && !strcmp(argv[1], "hop")) {
        extern int hb_app_defense_hop_test(int start, int refuse);
        extern unsigned hb_app_defense_hop_errors_test(void);
        extern unsigned hb_app_defense_hop_next_test(int start);
        const int start = atoi(argv[2]);
        const unsigned next = hb_app_defense_hop_next_test(start);
        const int ch = hb_app_defense_hop_test(start, atoi(argv[3]));
        printf("start=%d\nnext=%u\nchannel=%d\nhop_errors=%u\n", start, next, ch,
               hb_app_defense_hop_errors_test());
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "nfcwords")) {
        extern void hb_app_nfc_words(const char **w, const char **l1, const char **l2, uint32_t *col);
        extern void hb_app_nfc_simulate(const char *what, const char *owner);
        const char *w = "", *l1 = "", *l2 = "";
        uint32_t col = 0;
        hb_app_nfc_simulate(argv[2], argc > 3 ? argv[3] : "");
        hb_app_nfc_words(&w, &l1, &l2, &col);
        printf("word=%s\nline1=%s\nline2=%s\n", w, l1, l2);
        return 0;
    }
    // Docs are generated from the register, never typed beside it: a claim that
    // is refused in code cannot stay described as available in the README.
    if (argc > 1 && !strcmp(argv[1], "claims")) {
        // The registry is registered here, not by main(): the "shown by" column
        // reads it, and without this every row printed "launcher header" because
        // the scan found no apps at all.
        hb_apps_register_all();
        FILE *f = fopen("../../docs/CLAIMS.md", "w");
        if (!f) { printf("cannot write docs/CLAIMS.md\n"); return 1; }
        fprintf(f, "# Claim register\n\n");
        fprintf(f, "Generated by `./render claims` in `host/render` from `components/qareen/src/core/hb_claims.h`.\n");
        fprintf(f, "Do not edit this file by hand: change the register and regenerate.\n\n");
        fprintf(f, "State is derived from the three axes; PROVEN requires evidence ON HARDWARE "
                   "with a read-back confirmation and a named test.\n\n");
        fprintf(f, "| ID | Claim | State | Evidence | Confirmation | Decision | Record | Claimed by | Needs | Why |\n");
        fprintf(f, "| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |\n");
        for (size_t i = 0; i < HB_CLAIM_COUNT; i++) {
            const hb_claim_t *c = &hb_claims[i];
            char where[64] = "";
            for (size_t a = 0; a < hb_app_count(); a++) {
                const hb_app_t *app = hb_app_at(a);
                if (!app) continue;
                const char *cid = hb_claim_for_app(app->id);
                if (cid && strcmp(cid, c->id) == 0) {
                    size_t n = strlen(where);
                    snprintf(where + n, sizeof(where) - n, "%s%s", n ? ", " : "", app->name);
                }
            }
            char rec[72] = "none";
            if (c->test_id && c->hardware)
                snprintf(rec, sizeof rec, "%s on %s", c->test_id, c->hardware);
            fprintf(f, "| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |\n", c->id, c->text,
                    hb_cap_state_name(hb_claim_state(c)),
                    hb_evidence_name(c->evidence), hb_confirm_name(c->confirm),
                    hb_decision_name(c->decision), rec,
                    where[0] ? where : "no app", c->needs, c->why);
        }
        size_t proven = hb_claim_count_state(HB_CAP_PROVEN);
        size_t unproven = hb_claim_count_state(HB_CAP_UNPROVEN);
        size_t unver = hb_claim_count_state(HB_CAP_UNVERIFIED);
        size_t refused = hb_claim_count_state(HB_CAP_REFUSED);
        size_t absent = hb_claim_count_state(HB_CAP_ABSENT);
        fprintf(f, "\nEvery row above is drawn on the Capabilities screen. A row with no app\n"
                   "is a state the header or the boot path reports rather than an app's badge.\n");
        /* Five parts, because the register has five states and a row whose code is absent is not a refusal
         * the device makes. The parts are counted from the rows and the total is the row count, so a row a
         * future change cannot name makes this line stop adding up rather than quietly lose a number. */
        fprintf(f, "\n%u claims: %u proven, %u unproven, %u unverified, %u refused, %u absent.\n",
                (unsigned)HB_CLAIM_COUNT, (unsigned)proven, (unsigned)unproven,
                (unsigned)unver, (unsigned)refused, (unsigned)absent);
        fclose(f);
        // The counts line inside docs/FEATURE-INVENTORY.md is generated from the
        // same register, between markers, because the hand-written copy there
        // said "29 entries" and "PROVEN" long after both had stopped being true.
        {
            const char *inv = "../../docs/FEATURE-INVENTORY.md";
            FILE *g = fopen(inv, "r");
            if (!g) { printf("cannot read %s\n", inv); return 1; }
            static char buf[65536];
            size_t n = fread(buf, 1, sizeof buf - 1, g);
            buf[n] = 0;
            fclose(g);
            const char *open_m = "<!-- claim-counts:start -->";
            const char *close_m = "<!-- claim-counts:end -->";
            char *a = strstr(buf, open_m);
            char *b = a ? strstr(a, close_m) : NULL;
            if (!a || !b) { printf("%s: claim-counts markers missing\n", inv); return 1; }
            char line[320];
            /* D27: the second format string in this file, and it did not get the fifth state - the line it wrote said
             * "32 claims in the register: 23 unproven, 0 unverified, 0 refused, 0 proven", four buckets totalling 23
             * against a stated 32, with the nine ABSENT rows counted nowhere. docs-check diffs this line, so it
             * regenerated wrong and green. */
            snprintf(line, sizeof line,
                     "%u claims in the register: %u unproven, %u unverified, %u refused, "
                     "%u absent, %u proven. `docs/CLAIMS.md` is the table.",
                     (unsigned)HB_CLAIM_COUNT, (unsigned)unproven, (unsigned)unver,
                     (unsigned)refused, (unsigned)absent, (unsigned)proven);
            FILE *h = fopen(inv, "w");
            if (!h) { printf("cannot write %s\n", inv); return 1; }
            fwrite(buf, 1, (size_t)(a - buf), h);
            fprintf(h, "%s\n%s\n%s", open_m, line, close_m);
            fputs(b + strlen(close_m), h);
            fclose(h);
        }
        printf("wrote docs/CLAIMS.md (%u claims)\n", (unsigned)HB_CLAIM_COUNT);
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "check")) {
        int f = contrast_table();
        f += mark_check();
        mark_dump();
        printf("%s\n", f ? "CONTRAST FAILED" : "contrast ok");
        return f ? 1 : 0;
    }
    // The panel size comes from the board profile, so HB_BOARD=t-deck renders a
    // 320x240 frame instead of an 800x480 one wearing a T-Deck label. HB_SIZE
    // still overrides, for a size no profile declares.
    {
        const hb_caps_t *cap = hb_caps_active();
        /* Q237 closed: every row in the capability table carries a panel size, so the old
         * `cap && cap->width && cap->height` guard could not separate any case it was written for: it
         * read as a check and tested nothing. A profile with no panel now refuses to draw a frame
         * rather than falling through to the default size and rendering some other board's page. */
        if (!cap || !cap->width || !cap->height) {
            printf("render: the active profile declares no panel - there is no frame to draw\n");
            return 2;
        }
        W = cap->width; H = cap->height;
    }
    /* Q281: the log was initialised in one scene's setup, so every other frame rendered with logging off and
     * every product log line during a render went nowhere. "Moved into the log" then meant "made
     * unobservable", which is how a print could get a green gate. Initialised once, cleared per frame. */
    give_the_harness_a_volume();
    hb_log_init();

    if (getenv("HB_SIZE")) {
        int w = 0, h = 0;
        if (sscanf(getenv("HB_SIZE"), "%dx%d", &w, &h) == 2 && w > 0 && h > 0) { W = w; H = h; }
    }
    if (!hb_host_display_init(W, H)) { printf("no framebuffer\n"); return 1; }
    hb_apps_register_all();
    hb_ui_init();
    /* HB_HOLD_RADIO=<owner>:<mode> holds the radio for this frame, so a frame can show what the strip
     * draws while a scan owns the radio. The owners and modes are the real ones the apps pass; this is the
     * harness's own fixture, the same kind as the SIM tag, and it is the only way a host frame reaches the
     * state the strip is most likely to get wrong. */
    /* Q9b: the hold is taken here for every command (appcall, settingscall, a hand run), and again in a scene's own
     * process because a scene's knobs are set after the fork. */
    hold_radio_from_env();
    /* HB_RADIO_RELEASE=1 with HB_HOLD_RADIO: the radio is released and the strip ticks once more, so a
     * frame shows the strip after the crowd has passed. It is the fixture that proves the fit undoes its own
     * shedding: before Q259 the percentage, the brand, the logo, the version and the two radio glyphs stayed
     * gone for the life of the bar after one crowded moment, because the only unhide sites were the owner
     * mark and the FAT tag. */
    if (getenv("HB_RADIO_RELEASE")) {
        const char *hold = getenv("HB_HOLD_RADIO");
        char who[32] = "";
        char what[16] = "";
        if (hold && sscanf(hold, "%31[^:]:%15s", who, what) == 2) {
            hb_ui_tick();          /* the crowded pass, with the radio held */
            hb_hal_radio_release(&s_hold_lease);
            hb_ui_tick();          /* and the quiet pass after it: what the strip does when the crowd passes */
            settle(600);
        }
    }
    settle(200);

    // "glyphs": every character whose shape decides whether a number can be read
    // at a glance, one per cell, in the body face. check_layout.py compares the
    // bitmaps and fails a confusable pair (5/S, 0/O, 1/l/I, 8/B, 2/Z, 6/G).
    // A width in pixels, so a decision about whether a line of words fits is a
    // measurement rather than a guess. Prints the three faces the page uses, and
    // with a width argument the wrapped height at that width.
    if (argc > 2 && !strcmp(argv[1], "measure")) {
        const char *m = argv[2];
        const size_t n = strlen(m);
        printf("xs %d sm %d lg %d", (int)lv_text_get_width(m, n, hb_fonts()->f_xs, 0),
               (int)lv_text_get_width(m, n, hb_fonts()->f_sm, 0),
               (int)lv_text_get_width(m, n, hb_fonts()->f_lg, 0));
        if (argc > 3) {
            lv_point_t sz;
            lv_txt_get_size(&sz, m, hb_fonts()->f_xs, 0, 0, atoi(argv[3]), LV_TEXT_FLAG_NONE);
            printf("  wrap@%s xs %dx%d", argv[3], (int)sz.x, (int)sz.y);
        }
        printf("\n");
        return 0;
    }
    /* The gauge's arithmetic, driven with planted bytes: a board's I2C read cannot run here, but "is this a charge
     * at all" can, and that is the half that must refuse a stub. */
    if (argc > 1 && !strcmp(argv[1], "gauge")) {
        static const struct { const char *what; uint8_t b[2]; } cases[] = {
            { "real-78",    { 78, 0 } },
            { "real-100",   { 100, 0 } },
            { "soc-101",    { 101, 0 } },
            { "soc-255",    { 255, 1 } },
            { "volt-4100",  { 0x04, 0x10 } },
            { "volt-3200",  { 0x80, 0x0C } },
            { "volt-9000",  { 0x28, 0x23 } },
            { "keyboard-0", { 0, 0 } },
        };
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            const int soc = hb_gauge_decode_soc(cases[i].b), mv = hb_gauge_decode_mv(cases[i].b);
            printf("%s soc=%d soc_ok=%d mv=%d mv_ok=%d\n", cases[i].what, soc, hb_gauge_soc_ok(soc), mv,
                   hb_gauge_mv_ok(mv));
        }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "glyphs")) {
        static const char *SET = "0123456789OIlSBZGbgqo";
        hb_geo_out_t gg;
        hb_geo((uint16_t)W, (uint16_t)H, &gg);
        const lv_font_t *gf = hb_font_num(gg.face->body.cell_h);
        lv_obj_t *scr = lv_obj_create(NULL);
        lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
        lv_screen_load(scr);
        // As many per row as the panel holds at a 20 px pitch: a narrower panel
        // wraps rather than losing glyphs off the right edge.
        int gcols = (W - 4) / 20;
        if (gcols < 4) gcols = 4;
        for (int i = 0; SET[i]; i++) {
            char ch[2] = { SET[i], 0 };
            lv_obj_t *l = lv_label_create(scr);
            lv_label_set_text(l, ch);
            lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(l, gf, 0);
            lv_obj_set_pos(l, (lv_coord_t)(2 + (i % gcols) * 20), (lv_coord_t)(4 + (i / gcols) * 24));
        }
        settle(120);
        dump("glyphs");
        return 0;
    }

    // "recovery": the three boot-trust states, one frame each. The page must be
    // able to say which state it is in on every board, so each frame is rendered
    // at every board profile and each declares its own bands.
    if (argc > 2 && !strcmp(argv[1], "bootanim")) return proto_bootanim(argv[2]);
    if (argc > 1 && !strcmp(argv[1], "bootprobe")) {
        /* Q763: the boot check's verdict, printed rather than drawn. The harness produces the state either way - a
         * plain build stubs the check to ABSENT, render-crypto runs the real one - and until this existed nobody could
         * read which state a run was in without looking at a picture. It prints the state name and the reason, so a
         * fixture run can say VERIFIED and a plain run can say ABSENT in the same words the device would use. */
        /* Q763: the probe is the crypto build's, because the verdict needs the real crypto stack. The plain build has a
         * stubbed hash and no hb_crypto at all, so the block is compiled only where the answer can be real. */
#ifdef HB_HOST_CRYPTO
        /* Q766: the probe answers for the board it was asked about, so it selects that board before it asks - the same
         * order the page path uses, and the reason the probe said "this board is field-kit" whatever HB_BOARD named. */
        hb_profile_select(getenv("HB_BOARD"));
        char why[192] = "";
        const hb_boot_state_t st = hb_boot_trust_check();
        hb_boot_trust_state(why, sizeof why);
        printf("bootprobe|root: %s\n", hb_hal_storage_root());
        printf("bootprobe|mounted: %d\n", (int)hb_hal_storage_mounted());
        printf("bootprobe|state: %s\n", hb_boot_state_name(st));
        printf("bootprobe|why: %s\n", why);
        return st == HB_BOOT_VERIFIED ? 0 : (st == HB_BOOT_UNVERIFIABLE ? 2 : 3);
#else
        printf("bootprobe: this build has no crypto stack, so there is no verdict to print\n");
        return 3;
#endif
    }
    if (argc > 1 && !strcmp(argv[1], "recovery")) {
        // The reason line is composed from the board this frame is rendered on,
        // so a t-deck frame cannot show a t-embed manifest and call it verified.
        char vwhy[160];
        snprintf(vwhy, sizeof vwhy, "manifest v7 for %s, signature verified",
                 hb_caps_active() && hb_caps_active()->board ? hb_caps_active()->board : "unknown");
        struct { const char *name; hb_boot_state_t st; const char *why; } cases[] = {
            { "recovery-verified", HB_BOOT_VERIFIED, vwhy },
            { "recovery-absent",   HB_BOOT_ABSENT,   "no manifest on this device" },
            { "recovery-refused",  HB_BOOT_REFUSED,  "signature does not verify" },
        };
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            hb_ui_show_recovery(cases[i].st, cases[i].why);
            settle(200);
            s_recovery_fixture = cases[i].name;
            dump(cases[i].name);
            s_recovery_fixture = NULL;
        }
        return 0;
    }

    // "drivehash <scene>": does a delivered event repaint the panel? The same hash-before and
    // hash-after the lock probe uses, on any scene, so "the panel does not move" can be answered on a
    // page that is not the lock (Q638). Prints changed=yes|no and the pixel count that differs.
    if (argc > 2 && !strcmp(argv[1], "drivehash")) {
        if (!getenv("HB_DRIVE")) setenv("HB_DRIVE", "1", 1);
        /* Rule 30, applied to this probe before anything is measured: open the page it names, and refuse if
         * the page that drew is a different one. The first version of this branch took the name for a label
         * only, drew whatever the harness had up, and reported five boards of the same page under five
         * different names. */
        const char *want_page = argv[2];
        const bool lock_page = !strcmp(want_page, "lock");
        if (lock_page) {
            hb_lock_set_fake(true);
            hb_ui_show_lock(false);
        } else {
            hb_ui_show_home();
            hb_ui_open_app(want_page);
        }
        settle(300);
        if (!lock_page && strcmp(hb_ui_current_app(), want_page) != 0) {
            printf("FAIL drivehash names app '%s' and the page that drew is '%s'\n", want_page, hb_ui_current_app());
            return 1;
        }
        char pin0[8] = "";
        int cur0 = -1;
        if (lock_page) hb_lock_ui_state(pin0, sizeof pin0, &cur0);
        const uint32_t h0 = fb_hash();
        const size_t npx = (size_t)W * H;
        uint32_t *f0 = (uint32_t *)lv_malloc(npx * 4);
        if (f0) memcpy(f0, hb_host_display_fb(), npx * 4);
        dump("drivehash-before");
        drive_probe(argv[2]);
        settle(200);
        const uint32_t h1 = fb_hash();
        int diff = -1;
        if (f0) {
            const uint32_t *f1 = hb_host_display_fb();
            diff = 0;
            for (size_t i = 0; i < npx; i++) if (f0[i] != f1[i]) diff++;
            lv_free(f0);
        }
        dump("drivehash-after");
        /* The state, not only the pixels: on the lock the question is whether the digit the cursor is
         * on changed, and a highlight repaint is indistinguishable from that in a pixel count. */
        char pin1[8] = "";
        int cur1 = -1;
        if (lock_page) hb_lock_ui_state(pin1, sizeof pin1, &cur1);
        printf("drivehash|scene=%s|board=%s|hash_before=%08x|hash_after=%08x|changed=%s|px_diff=%d|px_total=%ld|pin_before=%s|pin_after=%s|cur_before=%d|cur_after=%d\n",
               argv[2], getenv("HB_BOARD") ? getenv("HB_BOARD") : "?", (unsigned)h0, (unsigned)h1,
               h0 == h1 ? "no" : "yes", diff, (long)npx, pin0, pin1, cur0, cur1);
        return 0;
    }

    // "lockboot": the lock reached the way the product reaches it - hb_ui_init() with a PIN set -
    // and then driven through the input device, not through hb_lock_ui_key(). The "lock" scene below
    // called hb_ui_show_lock() directly and then fed the pad itself, so it certified a screen whose
    // focus the boot path had already taken: the same instrument-driving-the-thing-it-measures defect
    // as the composite frame ((Q635, closed)).
    if (argc > 1 && !strcmp(argv[1], "lockboot")) {
        hb_lock_set_fake(true);
        hb_ui_init();
        settle(300);
        const uint32_t h0 = fb_hash();
        dump("lockboot-before");
        if (getenv("HB_DRIVE")) drive_probe("lockboot");
        settle(300);
        const uint32_t h1 = fb_hash();
        dump("lockboot-after");
        lv_obj_t *foc = hb_ui_group() ? lv_group_get_focused(hb_ui_group()) : NULL;
        printf("lockboot|hash_before=%08x|hash_after=%08x|changed=%s|focus=%s\n",
               (unsigned)h0, (unsigned)h1, h0 == h1 ? "no" : "yes",
               foc ? "an object" : "nothing");
        return 0;
    }

    // "lock": the lock screen driven by the same events a knob produces, so the
    // frame proves a person can enter a PIN and reach the launcher.
    if (argc > 1 && !strcmp(argv[1], "lock")) {
        hb_lock_set_fake(true);
        hb_ui_show_lock(false);
        settle(300);
        dump("lock");
        // 3241, one turn per digit and a press between them.
        const int turns[4] = { 3, 2, 4, 1 };
        for (int i = 0; i < 4; i++) {
            for (int k = 0; k < turns[i]; k++) hb_lock_ui_key(LV_KEY_NEXT);
            hb_lock_ui_key(LV_KEY_ENTER);
        }
        settle(400);
        dump("lock-unlocked");
        printf("after PIN: current app '%s'\n", hb_ui_current_app());
        return 0;
    }

    // "token": the token row's sentence, checked instead of described. The row is drawn, the token row's own text is
    // read, the Reveal button is pressed the way a finger presses it, and then the page is left and entered
    // again. A reveal that outlives the visit shows up as the third line reading the token, which is the
    // defect this mode exists for: it was a file static with one write and no reset.
    if (argc > 1 && !strcmp(argv[1], "token")) {
        hb_netmgr_set_fake_ap(true, "0123456789abcdef");
        /* The page is built once at start-up, when the access point is down and the token row does not
         * exist; the row is built now, so the fixture has to ask for the rebuild the way a refresh does. */
        hb_ui_refresh_settings();
        hb_ui_show_settings();
        settle(200);
        printf("token|entry=%s\n", hb_settings_token_row_text());
        /* Q711: what the cycle holds while the settings page is the page on the glass - the other half of the reading
         * that says a hidden page gives its rows back. A page whose rows are not in the cycle here cannot be driven by
         * the encoder at all, which is the risk of taking them out when the page is hidden. */
        if (getenv("HB_SETTINGS_LIST")) {
            lv_group_t *g = hb_ui_group();
            const unsigned total = lv_group_get_obj_count(g);
            unsigned visible = 0;
            for (unsigned i = 0; i < total; i++) {
                lv_obj_t *o = lv_group_get_obj_by_index(g, i);
                if (o && focus_visible(o)) visible++;
            }
            printf("settings|group=%u visible=%u\n", total, visible);
            for (unsigned i = 0; i < total; i++) {
                lv_obj_t *o = lv_group_get_obj_by_index(g, i);
                if (!o || focus_visible(o)) continue;
                lv_area_t a;
                lv_obj_get_coords(o, &a);
                printf("settings|hidden[%u] at %d,%d..%d,%d\n", i, (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2);
            }
        }
        lv_obj_t *rev = find_clickable_with_text(lv_screen_active(), "Reveal");
        printf("token|button=%s\n", rev ? "found" : "missing");
        /* The page draws the row's value in the sheet's upper case. A finder that wants one spelling and the page
         * that draws another is a probe reading its own word, so the second search is the same tap under the word
         * the page actually draws - and the entry line after it is what says whether the tap did anything. */
        if (!rev) {
            rev = find_clickable_with_text(lv_screen_active(), "REVEAL");
            printf("token|button_upper=%s\n", rev ? "found" : "missing");
        }
        if (rev) lv_obj_send_event(rev, LV_EVENT_CLICKED, NULL);
        settle(200);
        printf("token|tap=%s\n", hb_settings_token_row_text());
        hb_ui_show_home();
        settle(200);
        hb_ui_show_settings();
        settle(200);
        printf("token|back=%s\n", hb_settings_token_row_text());
        return 0;
    }

    // "lockset": the PIN is set from the glass. The harness presses the Settings row's own button
    // and enters four digits twice through the pad's own key path, the one a knob drives. Nothing
    // here calls hb_ui_show_lock(true): if the button is not on the row the flow reports
    // button=missing and the sweep fails, so a frame cannot stand in for a door nobody can open.
    if (argc > 1 && !strcmp(argv[1], "lockset")) {
        hb_lock_set_fake(false);
        hb_ui_show_settings();
        settle(300);
        lv_obj_t *btn = find_clickable_with_text(lv_screen_active(), "SET");
        printf("lockset|button=%s\n", btn ? "found" : "missing");
        if (btn) lv_obj_send_event(btn, LV_EVENT_CLICKED, NULL);
        settle(300);
        printf("lockset|entry=%s\n", tree_has_text(lv_screen_active(), "SET PIN") ? "SET PIN" : "no SET PIN");
        dump("lockset-entry");
        const int turns[4] = { 1, 2, 3, 4 };
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < 4; i++) {
                for (int k = 0; k < turns[i]; k++) hb_lock_ui_key(LV_KEY_NEXT);
                hb_lock_ui_key(LV_KEY_ENTER);
            }
        settle(400);
        dump("lockset-done");
        printf("lockset|row=%s\n", tree_has_text(lv_screen_active(), "PIN set") ? "PIN set" : "no PIN set");
        printf("lockset|pin=%s\n", hb_lock_is_set() ? "set" : "unset");
        return 0;
    }

    // "app <id>": open one application view against the fake HAL and dump it, so
    // an app repair can carry a frame instead of a claim that it compiles.
    //
    // HB_FORCE_REFUSAL=<code> makes hb_ui_open_app draw the refusal page for that result
    // instead of the launch's own. It exists so each refusal sentence can be rendered without
    // the device state that produces it: a frame from it proves the sentence fits the card and
    // says nothing about whether an operator can reach that state. Reachability is a code
    // question, not a rendering. The six frames of Q200's sentences were made this way:
    //   HB_FORCE_REFUSAL=-10 ./render app recon   (and -11, -12, -6, -13, -2)
    if (argc > 2 && !strcmp(argv[1], "app")) {
        // The fake HAL serves this board, so the frame grants what the app
        // declares before opening it: a permission refusal is its own scene
        // (05-scope-denied) and is not what an app-box frame is showing.
        const hb_app_t *a = hb_app_find(argv[2]);
        if (a && a->perms) { hb_perm_grant(a->perms); printf("app %s: granted 0x%08x for this frame\n", argv[2], (unsigned)a->perms); }
        /* HB_PRESS_ROW is the sweep's knob: one row, by the label a person reads, on any app page - so a page's
         * actions can be pressed in a frame without a scene apiece, and a page whose rows are not pressable says so
         * instead of rendering the state before the press and reading as the state after it. */
        const char *press = getenv("HB_PRESS_ROW") ? getenv("HB_PRESS_ROW") : app_fixture(argv[2]);
        /* A5: a page whose effect the gate must allow needs a scope before it opens, and the token door is the one the
         * appcall path already uses. Without it every frame of a gated page is the refused one, which is a state the
         * page must also draw - but it is not the only one it has to get right. */
        if (getenv("HB_SCOPE_TOKEN")) install_scope_token(getenv("HB_SCOPE_TOKEN"));
        hb_ui_open_app(argv[2]);
        settle(400);
        if (getenv("HB_GEOM")) geom_tree(lv_screen_active(), 0);
        char name[96];
        s_shell = "app";
        snprintf(name, sizeof name, "app-%s", argv[2]);
        /* Q881: the populated frame. With HB_CAPTURE the host HAL delivers a synthetic capture to the app's own
         * callback, so this frame is the page with rows in it - the state none of the empty frames ever showed. */
        if (getenv("HB_CAPTURE")) snprintf(name, sizeof name, "app-%s-full", argv[2]);
        /* A6: a page with more than two states needs a frame apiece, and two states cannot both be called "full". The
         * suffix names the state, and it is the sweep's to choose. */
        if (getenv("HB_FRAME_SUFFIX"))
            snprintf(name, sizeof name, "app-%s-%s", argv[2], getenv("HB_FRAME_SUFFIX"));
        dump(name);
        /* The fixture names the row or rows to press, and the surface behind them is a frame of its own: a
         * scene that stops at the options surface has no scan result on it, and the list is where the rows
         * are dense enough to be clipped. It was dumped by hand once and then removed to keep the tree
         * green, which meant the only frame of the list was a frame nobody rendered. */
        if (press) {
            char list[64];
            snprintf(list, sizeof list, "%s", press);
            press_rows(press, argv[2]);
            if (getenv("HB_GEOM")) geom_tree(lv_screen_active(), 0);
            snprintf(name, sizeof name, getenv("HB_PRESS_ROW") ? "app-%s-press" : "app-%s-results", argv[2]);
            dump(name);
        }
        /* Q638: the shell's back on a panel with no page header is the strip chevron. This drives the dial onto it
         * and presses it, so the focus ring and the page the press lands on are frames and not a claim. */
        if (getenv("HB_BACK_DRIVE")) {
            lv_group_t *g = hb_ui_group();
            lv_obj_t *back = NULL;
            for (uint32_t i = 0; g && i < lv_group_get_obj_count(g); i++) {
                lv_obj_t *o = lv_group_get_obj_by_index(g, i);
                if (o && hb_ui_is_back(o)) { back = o; break; }
            }
            if (!back) { fprintf(stderr, "render: %s: no back control in the group\n", argv[2]); exit(3); }
            lv_group_focus_obj(back);
            settle(300);
            printf("back box x=%d y=%d w=%d h=%d focused=%s\n", (int)lv_obj_get_x(back), (int)lv_obj_get_y(back),
                   (int)lv_obj_get_width(back), (int)lv_obj_get_height(back),
                   g && lv_group_get_focused(g) == back ? "this" : "another");
            snprintf(name, sizeof name, "app-%s-backfocus", argv[2]);
            dump(name);
            /* The indev delivers this exact event on a press: lv_indev.c:857 sends LV_EVENT_CLICKED to the focused
             * object when ENTER is released, so sending it here is what the board's SELECT does, not a shortcut
             * around it. lv_group_send_data alone only sends LV_EVENT_KEY, which an image has nothing to do with. */
            lv_obj_send_event(back, LV_EVENT_CLICKED, NULL);
            settle(400);
            snprintf(name, sizeof name, "app-%s-backpress", argv[2]);
            dump(name);
            printf("app %s: after the back press the page is '%s'\n", argv[2], hb_ui_current_app());
        }
        /* Q616: the app pages get the driven line too. They were outside the probe while it lived in the shell scene
         * loop, which is how fifty-three app rows were written into a debt file with no line that could ever close
         * them. Same question, same four outcomes, same file. */
        if (getenv("HB_DRIVE")) {
            drive_probe(name);
            /* The frame above is the page before the presses. A driven page is a different picture, and a claim about
             * what a press drew has to be made from a frame that was taken after it: the same dump, one name on. */
            char driven[112];
            snprintf(driven, sizeof driven, "%s-driven", name);
            dump(driven);
        }
        printf("app %s: page '%s'\n", argv[2], hb_ui_current_app());
        return 0;
    }

    // "appcall <id> <option>": press one of an app's option rows against the fake HAL
    // and print what the screen says before and after. The app layer had no host
    // coverage at all - every render suite was core-level - which is the cheapest
    // explanation for Q80 and Q81 reaching the tip: a defect in a UI callback was
    // invisible to every test we ran. This asserts the row, not the state variable.
    if (argc > 3 && !strcmp(argv[1], "appcall")) {
        const hb_app_t *a = hb_app_find(argv[2]);
        if (a && a->perms) hb_perm_grant(a->perms);
        if (getenv("HB_SCOPE_TOKEN")) install_scope_token(getenv("HB_SCOPE_TOKEN"));
        hb_ui_open_app(argv[2]);
        settle(400);
        /* The 18 Dec audit, item 22: this read the retired app box, and every page has been built on the sheet since
         * the redesign - so appcall answered "built no box" for every app and the app-layer cases below it measured
         * nothing. The surface it reads now is the one the pages draw: the sheet's body for the rows, the head for the
         * page's state word, and the band for the sentence the page says about what just happened. */
        lv_obj_t *body = hb_sheet_body();
        if (!body) { printf("appcall: %s built no sheet page\n", argv[2]); return 1; }
        const char *row = getenv("HB_ROW") ? getenv("HB_ROW") : "LEVEL";
        const char *foot = hb_sheet_say_note_text() ? hb_sheet_say_note_text() : "";
        printf("before|state=%s|footer=%s|%s=%s\n", hb_sheet_head_word(), foot, row, sheet_row_value_text(body, row));
        for (int32_t i = 0, n = 0; i < (int32_t)lv_obj_get_child_count(body); i++) {
            lv_obj_t *r = lv_obj_get_child(body, i);
            const char *t = sheet_row_title(r);
            if (t) printf("option|%d|%s\n", n++, t);
        }
        // A comma-separated list presses several options in order, so a case can set
        // a value and then exercise the path that must not overwrite it.
        char list[64];
        snprintf(list, sizeof list, "%s", argv[3]);
        for (char *tok = strtok(list, ","); tok; tok = strtok(NULL, ",")) {
            lv_obj_t *opt = sheet_row_by_index(body, atoi(tok));
            if (!opt) { printf("appcall: no option %s\n", tok); return 1; }
            lv_obj_send_event(opt, LV_EVENT_CLICKED, NULL);
            /* HB_APPCALL_SETTLE: how long a press is given to reach its own outcome. A press that starts a task
             * reads "scanning" at 300 ms and its refusal a moment later, so a case about the refusal would read the
             * state before the refusal existed. */
            settle(getenv("HB_APPCALL_SETTLE") ? (uint32_t)atoi(getenv("HB_APPCALL_SETTLE")) : 300);
            const char *f2 = hb_sheet_say_note_text() ? hb_sheet_say_note_text() : "";
            printf("after|state=%s|footer=%s|%s=%s\n", hb_sheet_head_word(), f2, row,
                   sheet_row_value_text(hb_sheet_body() ? hb_sheet_body() : body, row));
        }
        return 0;
    }

    // "apps": the registry, one id per line. The sweep used to carry a hand-written
    // list of sixteen app ids; this is what makes the list derived, so an app that
    // is registered and never rendered cannot hide.
    /* "scroller": the page's scroll region, measured - its height, its content height, and whether LVGL reports it
     * scrollable. Q833's counter guessed at this from content_height and got the cardputer wrong; this is the number. */
    /* "budget": the sheet's chrome budget on this panel, one line. What the head spends, what the foot spends, what the
     * body gets, and the panel it comes out of - the four numbers a layout trade is decided from, read from the objects
     * the page is actually built with rather than from the drawing. */
    if (argc > 1 && !strcmp(argv[1], "budget")) {
        hb_ui_show_settings();
        for (int i = 0; i < 8; i++) { hb_ui_tick(); settle(120); }
        lv_obj_t *body = hb_app_body_last();
        /* Every number in this row is read after the same settle, and the row adds up on its face:
         * panel = strip + page, page = head + foot + body + residual, where residual is what the page spends that is not
         * the head, the foot or the body (the notice band and the page's own padding). A budget that needs arithmetic to
         * trust is a guess with decimals. */
        const int page_h = H - HB_STRIP_H;
        const int head = hb_sheet_head_h(), foot = hb_sheet_foot_h();
        const int bh = body ? (int)lv_obj_get_height(body) : -1;
        const int by = body ? (int)lv_obj_get_y(body) : -1;
        const int resid = bh < 0 ? -1 : page_h - head - foot - bh;
        printf("budget|board=%s|panel_h=%d|strip=%d|page_h=%d|head=%d|foot=%d|body=%d|body_y=%d|residual=%d"
               "|body_max_scroll=%d\n",
               getenv("HB_BOARD") ? getenv("HB_BOARD") : "?", H, HB_STRIP_H, page_h, head, foot, bh, by, resid,
               body ? (int)lv_obj_get_scroll_bottom(body) : -1);
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "scroller")) {
        hb_ui_show_settings();
        /* The page is 100% of its content parent, so it is only as tall as that parent has been laid out to. Give the
         * screen the same warm-up a scene gets before measuring anything. */
        for (int i = 0; i < 8; i++) { hb_ui_tick(); settle(120); }
        /* The settings page is its own object, not the active screen - the walk starts where the page is. */
        lv_obj_t *scr = hb_ui_settings_page();
        printf("page|h=%d|hidden=%s|parent_h=%d\n", scr ? (int)lv_obj_get_height(scr) : -1,
               scr && lv_obj_has_flag(scr, LV_OBJ_FLAG_HIDDEN) ? "yes" : "no",
               scr && lv_obj_get_parent(scr) ? (int)lv_obj_get_height(lv_obj_get_parent(scr)) : -1);
        lv_obj_t *best = NULL;
        int32_t best_over = 0;
        lv_obj_t *stack[512];
        int sp = 0;
        if (scr) stack[sp++] = scr;
        while (sp > 0) {
            lv_obj_t *o = stack[--sp];
            if (!o) continue;
            const int32_t hgt = lv_obj_get_height(o);
            const int32_t ch = lv_obj_get_content_height(o);
            const bool sc = lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE);
            const lv_dir_t dir = lv_obj_get_scroll_dir(o);
            /* Every box that either scrolls or has content taller than itself: the two shapes the counter has to tell
             * apart, printed so the answer is read off the objects and not inferred from the frame. */
            if (sc || ch > hgt) {
                printf("box|h=%d|content_h=%d|scrollable=%s|dir=%s|children=%u|scroll_y=%d\n",
                       (int)hgt, (int)ch, sc ? "yes" : "no",
                       (dir & LV_DIR_VER) ? ((dir & LV_DIR_HOR) ? "both" : "ver") : ((dir & LV_DIR_HOR) ? "hor" : "none"),
                       (unsigned)lv_obj_get_child_count(o), (int)lv_obj_get_scroll_y(o));
            }
            if (sc && hgt > 0 && ch - hgt > best_over) {
                best_over = ch - hgt; best = o;
            }
            uint32_t c = lv_obj_get_child_count(o);
            for (uint32_t i = 0; i < c && sp < 511; i++) stack[sp++] = lv_obj_get_child(o, (int32_t)i);
        }
        /* The page's own scroll extent, measured from the children's boxes rather than from lv_obj_get_content_height:
         * that call returns the content AREA (height minus padding), so "content taller than the box" can never be true
         * and the counter built on it could never fire. The children's union is the number the eye sees. */
        if (scr && lv_obj_get_child_count(scr) > 0) {
            lv_area_t u;
            lv_obj_get_coords(lv_obj_get_child(scr, 0), &u);
            for (uint32_t i = 1; i < lv_obj_get_child_count(scr); i++) {
                lv_area_t c;
                lv_obj_get_coords(lv_obj_get_child(scr, (int32_t)i), &c);
                if (c.y1 < u.y1) u.y1 = c.y1;
                if (c.y2 > u.y2) u.y2 = c.y2;
            }
            const int32_t extent = u.y2 - u.y1;
            const int32_t page_h = (int32_t)lv_obj_get_height(scr);
            const int32_t can = (int32_t)lv_obj_get_scroll_bottom(scr);
            const int32_t before = (int32_t)lv_obj_get_scroll_y(scr);
            lv_obj_scroll_by(scr, 0, -extent, LV_ANIM_OFF);
            lv_obj_update_layout(scr);
            const int32_t after = (int32_t)lv_obj_get_scroll_y(scr);
            lv_obj_scroll_by(scr, 0, -before - after, LV_ANIM_OFF);
            lv_obj_update_layout(scr);
            printf("extent|first_y1=%d|last_y2=%d|children_extent=%d|page_h=%d|over=%d|scroll_bottom=%d|"
                   "scroll_y=%d|after_full_drive=%d\n",
                   (int)u.y1, (int)u.y2, (int)extent, (int)page_h, (int)(extent - page_h), (int)can,
                   (int)before, (int)after);
        }
        if (getenv("HB_GEOM")) geom_tree(scr, 0);
        printf("scroller|board=%s|%dx%d|found=%s|h=%d|content_h=%d|scrollable=%s|over=%d\n",
               getenv("HB_BOARD") ? getenv("HB_BOARD") : "?", W, H, best ? "yes" : "no",
               best ? (int)lv_obj_get_height(best) : -1, best ? (int)lv_obj_get_content_height(best) : -1,
               best && lv_obj_has_flag(best, LV_OBJ_FLAG_SCROLLABLE) ? "yes" : "no", (int)best_over);
        return 0;
    }

    /* "rows": every object on the settings page that LVGL will scroll, with what a drive does to it. Q835 was three
     * 26 px rows that moved 12 px on every drive and never stopped; this asks the objects, so the claim "the rows no
     * longer scroll" is a measurement and not a code reading. It has no plant: adding the flag back at run time does not
     * restore the scroll extent, so the red is the pre-fix source built and run the same way - 4 moving regions before,
     * 1 after, and the 1 is the page, which scrolls by design. */
    if (argc > 1 && !strcmp(argv[1], "rows")) {
        hb_ui_show_settings();
        settle(400);
        lv_obj_t *pg = hb_ui_settings_page();
        int found = 0;
        if (pg != NULL) {
            lv_obj_t *st[512];
            int sp = 0;
            st[sp++] = pg;
            while (sp > 0) {
                lv_obj_t *o = st[--sp];
                if (lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) && (lv_obj_get_scroll_dir(o) & LV_DIR_VER)
                    && lv_obj_get_child_count(o) > 0) {
                    int moved = 0;
                    for (int k = 0; k < 8; k++) {
                        const int32_t a = lv_obj_get_scroll_y(o);
                        lv_obj_scroll_by(o, 0, -32, LV_ANIM_OFF);
                        lv_obj_update_layout(o);
                        const int32_t b = lv_obj_get_scroll_y(o);
                        if (b == a) break;
                        moved += (int)(b < a ? a - b : b - a);
                    }
                    if (moved > 0) found++;
                    {
                        const char *first = "";
                        for (uint32_t i = 0; i < lv_obj_get_child_count(o) && i < 3; i++) {
                            lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
                            if (lv_obj_check_type(c, &lv_label_class)) { first = lv_label_get_text(c); break; }
                        }
                        printf("row|h=%d|children=%u|moved_in_8_drives=%d|first=%s\n", (int)lv_obj_get_height(o),
                               (unsigned)lv_obj_get_child_count(o), moved, first);
                    }
                    lv_obj_scroll_to_y(o, 0, LV_ANIM_OFF);
                    lv_obj_update_layout(o);
                }
                const uint32_t c = lv_obj_get_child_count(o);
                for (uint32_t i = 0; i < c && sp < 511; i++) st[sp++] = lv_obj_get_child(o, (int32_t)i);
            }
        }
        printf("rows|board=%s|scrollable_and_moving=%d\n", getenv("HB_BOARD") ? getenv("HB_BOARD") : "?", found);
        return 0;
    }

    /* "settingscall <ap|xfer>": press one of the settings page's two switches through its own callback and read back the
     * refusal the page drew, from the label on the page rather than from the variable behind it. */
    if (argc > 2 && !strcmp(argv[1], "settingscall")) {
        hb_ui_show_settings();
        settle(400);
        /* Q834's second half: a page scrolled before the press must still be where the person left it after the
         * rebuild, so the sentence the press produced is on the glass. The offset is an argument because a fixed one
         * would only ever test the page at one position. */
        lv_obj_t *pg0 = hb_ui_settings_page();
        int32_t y_before = 0;
        if (argc > 3 && pg0 != NULL) {
            lv_obj_update_layout(pg0);
            lv_obj_scroll_to_y(pg0, atoi(argv[3]), LV_ANIM_OFF);
            lv_obj_update_layout(pg0);
            settle(200);
            y_before = lv_obj_get_scroll_y(pg0);
        }
        /* "none" presses nothing: the control that proves the count can be zero on a page that says nothing. */
        if (strcmp(argv[2], "none") != 0) { hb_ui_settings_press(argv[2]); settle(400); }
        if (argc > 3 && pg0 != NULL) {
            lv_obj_update_layout(pg0);
            printf("rebuild|scroll_before=%d|scroll_after=%d|kept=%s\n", (int)y_before,
                   (int)lv_obj_get_scroll_y(pg0), lv_obj_get_scroll_y(pg0) == y_before ? "yes" : "no");
        }
        lv_obj_t *pg = hb_ui_settings_page();
        /* Q834: the sentence is no longer a child of the page - it is the strip pinned above the scroller - so the
         * instrument walks the content area the page sits in, or it would report "no sentence" for the page that is
         * showing one. */
        /* The notice is read from the object that holds it, and the page is still scanned for a stale sentence left
         * behind as a child: the count is the notice plus anything the page itself still says. */
        const char *notice = hb_ui_settings_notice_text();
        if (notice) printf("note|%s\n", notice);
        const int found = (notice ? 1 : 0) + settings_notes(pg, 0, getenv("HB_DUMP_LABELS") != NULL);
        /* A frame as well as the string: a label read back proves the sentence exists, a frame proves it fits and can be
         * read on the panel. The note row on a 170x320 is where a sentence goes to die. */
        s_shell = "settings";
        dump("07-settings-refused");
        printf("settingscall|%s|notes=%d|page=%s\n", argv[2], found, pg ? "found" : "null");
        if (argc > 3 && pg0 != NULL) {
            /* Q834: the notice gone, the page at the same offset and its full height again - the second half of the
             * proof, because a strip that stayed would be covering the page the person was reading. */
            hb_ui_settings_notice(NULL, NULL);
            lv_obj_update_layout(pg0);
            printf("dismissed|scroll=%d|notice=%s\n", (int)lv_obj_get_scroll_y(pg0), "gone");
            dump("08-settings-notice-gone");
        }
        if (argc > 3 && pg0 != NULL) {
            /* The control, after the frame: a page that keeps its position must still let go of it. If the rebuild
             * pinned the offset, this is where it shows - the same page, the same run, moved by the person. */
            lv_obj_scroll_to_y(pg0, 0, LV_ANIM_OFF);
            lv_obj_update_layout(pg0);
            const int32_t moved = lv_obj_get_scroll_y(pg0);
            printf("control|scroll_to=0|read=%d|moved=%s\n", (int)moved, moved == 0 ? "yes" : "no");
            lv_obj_scroll_to_y(pg0, (int32_t)atoi(argv[3]), LV_ANIM_OFF);
            lv_obj_update_layout(pg0);
        }
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "apps")) {
        for (size_t i = 0; i < hb_app_count(); i++) {
            const hb_app_t *a = hb_app_at(i);
            if (a && a->id) printf("%s\n", a->id);
        }
        return 0;
    }

    // "scenes": the scene table, one name per line. Q300: the sweep printed its frame count and never compared
    // it, so a scene deleted from the table took its frame with it and the line still read "0 failed". The
    // expectation comes from here, the same place the frames do.
    if (argc > 1 && !strcmp(argv[1], "scenes")) {
        for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++) printf("%s\n", SCENES[i].name);
        return 0;
    }

    // "holdtile [turns]": Q724's probe, written the way the defect needs to be asked - a detent first, so the ring is
    // on a tile and not on the footer object, then the hold, then the page identity over the frames in which a
    // deferred click would land. What it reads at 0f90e46f on t-embed-cc1101: ring_on=Wi-Fi Lab, and the page is the
    // launcher after the hold and stays the launcher. So the harness does NOT reproduce what the browser showed, and
    // it is not for want of asking the right question: site/sim.js holdStart calls _qareen_hold, which calls
    // hb_stub_rt_hold - the same stub call this probe makes. Q724 stays open on that contradiction rather than on a
    // mechanism nobody has read.
    if (argc > 1 && !strcmp(argv[1], "holdtile")) {
        const int turns = argc > 2 ? atoi(argv[2]) : 1;
        const char *board = getenv("HB_BOARD") ? getenv("HB_BOARD") : "?";
        settle(200);
        printf("holdtile|board=%s|before=%s\n", board, hb_ui_current_app()[0] ? hb_ui_current_app() : "(launcher)");
        for (int i = 0; i < turns; i++) { hb_stub_rt_key('>'); settle(120); }
        lv_obj_t *f = hb_ui_group() ? lv_group_get_focused(hb_ui_group()) : NULL;
        printf("holdtile|turns=%d|step_ms=%d|ring_on=%s|page=%s\n", turns, argc > 3 ? atoi(argv[3]) : 10, f && hb_tile_label(f) ? hb_tile_label(f) : "(none)",
               hb_ui_current_app()[0] ? hb_ui_current_app() : "(launcher)");
        hb_stub_rt_hold(900);
        /* The module's frame loop is coarse - about ten frames a second in a browser tab - so the 800 ms back and the
         * 900 ms release land in the same frame there and in separate frames here. The step is the whole question this
         * probe exists to ask: at 10 ms the deletion is processed before the release and the click is dropped; at the
         * module's own step the two arrive together. */
        const int step = argc > 3 ? atoi(argv[3]) : 10;
        for (int t = 0; t < (step >= 100 ? 6 : 6); t++) {
            settle(step >= 100 ? step * 5 : 500);
            printf("holdtile|t+%d|page=%s\n", (t + 1) / 2,
                   hb_ui_current_app()[0] ? hb_ui_current_app() : "(launcher)");
        }
        printf("holdtile|after_hold|page=%s|opened=%s\n",
               hb_ui_current_app()[0] ? hb_ui_current_app() : "(launcher)",
               hb_ui_current_app()[0] ? "yes" : "no");
        return 0;
    }

    // "lifecycle [id] [radio-owner]": the launch path itself, not a picture of it.
    // Open an app, go Home, open it again, and count what the two launches left
    // behind. Q60-Q62 closed were a second timer per launch and a radio the stopped app
    // still held; this scene fails on either, so the repair has a check instead of
    // a claim that it compiles.
    if (argc > 1 && !strcmp(argv[1], "lifecycle")) {
        const char *id = argc > 2 ? argv[2] : "wifi";
        const char *radio = argc > 3 ? argv[3] : "wifi-lab";
        int fail = 0;
        const hb_app_t *a = hb_app_find(id);
        if (a && a->perms) hb_perm_grant(a->perms);
        const unsigned rest = timer_count();
        hb_ui_open_app(id);
        settle(300);
        const unsigned first = timer_count();
        printf("launch:  state=%d timers=%u (at rest %u) radio='%s'\n",
               (int)hb_app_state(id), first, rest, hb_hal_radio_owner());
        // Some apps take the radio when the action starts, not when the page
        // opens, so the owner is recorded here rather than demanded. What matters
        // is that Home gives it back, which the check below asserts.
        char held[32];
        snprintf(held, sizeof held, "%s", hb_hal_radio_owner());
        if (!held[0]) printf("  note: this app does not hold the radio at launch\n");
        (void)radio;
        const hb_result_t again = hb_app_launch(id);
        printf("relaunch while running: result=%d\n", (int)again);
        /* An app whose start hook refuses for a resource it has not got never reaches the running state, and this
         * scenario then asked it for HB_ERR_STATE and failed it for answering honestly. csi is that app on the host:
         * since Q364 closed, start_csi returns the refusal instead of marking the app running over a failed open, so
         * the lifecycle of a *running* csi cannot be measured here at all - the harness has no channel-state interface
         * to give it. What can be measured is that the second launch is refused for the same reason as the first,
         * which is what an operator pressing it twice would see. Said on its own line rather than left implicit. */
        if (hb_app_state(id) != HB_APP_RUNNING) {
            printf("  note: the app is not running - its start hook refused (state %d), so this measures the refusal\n",
                   (int)hb_app_state(id));
            if (again == HB_OK) {
                printf("  FAIL: a second launch was accepted for an app that is not running\n"); fail++;
            }
        } else if (again != HB_ERR_STATE) {
            printf("  FAIL: a second launch of a running app was accepted\n"); fail++;
        }
        hb_ui_show_home();
        settle(300);
        printf("home:    state=%d timers=%u radio='%s' fg='%s'\n",
               (int)hb_app_state(id), timer_count(), hb_hal_radio_owner(), hb_app_foreground());
        if (hb_app_state(id) != HB_APP_STOPPED) {
            printf("  FAIL: Home left the app running\n"); fail++;
        }
        if (held[0] && hb_hal_radio_owner()[0]) {
            printf("  FAIL: Home left the radio held by '%s'\n", hb_hal_radio_owner()); fail++;
        }
        if (timer_count() != rest) {
            printf("  FAIL: Home left %d timer(s) behind\n", (int)timer_count() - (int)rest); fail++;
        }
        hb_ui_open_app(id);
        settle(300);
        const unsigned second = timer_count();
        printf("relaunch: state=%d timers=%u radio='%s'\n",
               (int)hb_app_state(id), second, hb_hal_radio_owner());
        if (second != first) {
            printf("  FAIL: the second launch added %d timer(s)\n", (int)second - (int)first); fail++;
        }
        printf("lifecycle %s: %d failed\n", id, fail);
        return fail ? 1 : 0;
    }

    // "typed <app>": N9. Type HB_TYPE into the focused field of an app through the indevs HB_BOARD declares and
    // print what the field holds. With HB_POLL_COST_MS=1 the poll takes a millisecond, as an I2C read does.
    if (argc > 2 && !strcmp(argv[1], "typed")) {
        const hb_app_t *a = hb_app_find(argv[2]);
        if (a && a->perms) hb_perm_grant(a->perms);
        hb_ui_open_app(argv[2]);
        settle(400);
        hb_input_indev_init_for(hb_profile_by_id(getenv("HB_BOARD")));
        hb_input_indev_attach_group(hb_ui_group());
        printf("typed|indev=%s\n", hb_input_indev_kind());
        for (int i = 0; i < 60; i++) { lv_tick_inc(10); lv_timer_handler(); }
        lv_obj_t *f = lv_group_get_focused(hb_ui_group());
        printf("typed|field=%s\n", f && lv_obj_check_type(f, &lv_textarea_class) ? lv_textarea_get_text(f) : "(no field)");
        /* "typed <app> <text>": type the text into the field one key at a time through the object's own key event, then
         * press ENTER, and take the frame. A field read back proves the ring reached it; the frame proves the command
         * ran and its output is in the transcript. */
        if (argc > 3 && f && lv_obj_check_type(f, &lv_textarea_class)) {
            for (const char *c = argv[3]; *c; c++) {
                uint32_t k = (uint32_t)(unsigned char)*c;
                lv_obj_send_event(f, LV_EVENT_KEY, &k);
                lv_tick_inc(10);
                lv_timer_handler();
            }
            printf("typed|typed_in=%s\n", lv_textarea_get_text(f));
            uint32_t k = LV_KEY_ENTER;
            lv_obj_send_event(f, LV_EVENT_KEY, &k);
            settle(400);
            s_shell = "terminal";
            dump("app-terminal-typed");
        }
        return 0;
    }

    // "editing <app>": N8. An app that puts the shared group in edit mode must hand it back. Open it, leave by
    // Home, turn the encoder one detent and read whether the group is still editing and whether focus moved.
    // In edit mode an encoder changes the focused object's value instead of moving focus, so a group left
    // editing is an encoder that stops navigating after one visit.
    if (argc > 2 && !strcmp(argv[1], "editing")) {
        lv_group_t *g = hb_ui_group();
        const hb_app_t *a = hb_app_find(argv[2]);
        if (a && a->perms) hb_perm_grant(a->perms);
        hb_ui_open_app(argv[2]);
        settle(400);
        printf("editing|inside=%d\n", (int)lv_group_get_editing(g));
        hb_ui_show_home();
        settle(400);
        lv_obj_t *before = lv_group_get_focused(g);
        printf("editing|home=%d\n", (int)lv_group_get_editing(g));
        lv_group_focus_next(g);
        settle(200);
        lv_obj_t *after = lv_group_get_focused(g);
        printf("editing|after_turn=%d moved=%d\n", (int)lv_group_get_editing(g), (int)(before != after));
        return 0;
    }

    // "backfocus <app>": Q524 closed's failing direction. Open an app, come back the way Back does, and
    // print what the group holds - a cursor on the launcher is visible, a row of the page that was
    // left is not. Same LVGL key path the encoder uses.
    if (argc > 2 && !strcmp(argv[1], "backfocus")) {
        const hb_app_t *a = hb_app_find(argv[2]);
        if (!a) { fprintf(stderr, "render: no app '%s'\n", argv[2]); return 3; }
        if (a->perms) hb_perm_grant(a->perms);
        lv_group_t *g = hb_ui_group();
        printf("group objects before: %u\n", (unsigned)lv_group_get_obj_count(g));
        if (getenv("HB_BACKFOCUS_LIST")) {
            const unsigned nb = lv_group_get_obj_count(g);
            for (unsigned i = 0; i < nb; i++) {
                lv_obj_t *o = lv_group_get_obj_by_index(g, i);
                if (!o) continue;
                lv_area_t a;
                lv_obj_get_coords(o, &a);
                const char *txt = "";
                if (lv_obj_check_type(o, &lv_label_class)) txt = lv_label_get_text(o);
                else if (lv_obj_get_child_count(o) > 0) {
                    lv_obj_t *c0 = lv_obj_get_child(o, 0);
                    if (c0 && lv_obj_check_type(c0, &lv_label_class)) txt = lv_label_get_text(c0);
                }
                printf("before[%u] visible=%d at %d,%d..%d,%d '%s'\n", i, (int)focus_visible(o),
                       (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2, txt ? txt : "");
            }
        }
        hb_ui_open_app(argv[2]);
        settle(400);
        printf("page after open: '%s'\n", hb_ui_current_app());
        focus_report("focused in the app", lv_group_get_focused(g));
        hb_ui_show_home();
        settle(400);
        printf("page after back: '%s'\n", hb_ui_current_app());
        focus_report("focused after back", lv_group_get_focused(g));
        /* What the cycle holds after Back, and how much of it a person can see: a row of the page that was left is
         * in the group and hidden, so the two numbers part company when the page is not cleaned out of it. */
        {
            unsigned total = lv_group_get_obj_count(g), visible = 0;
            for (unsigned i = 0; i < total; i++) {
                lv_obj_t *o = lv_group_get_obj_by_index(g, i);
                if (o && focus_visible(o)) visible++;
            }
            printf("group after back: %u objects, %u visible\n", total, visible);
            /* Q711: the sentence above says the page that was left is still in the cycle, which is an inference from
             * two numbers. HB_BACKFOCUS_LIST prints what the cycle actually holds, so the claim is made from the
             * objects and not from the count. */
            if (getenv("HB_BACKFOCUS_LIST")) {
                for (unsigned i = 0; i < total; i++) {
                    lv_obj_t *o = lv_group_get_obj_by_index(g, i);
                    if (!o) continue;
                    lv_area_t a;
                    lv_obj_get_coords(o, &a);
                    printf("group[%u] visible=%d at %d,%d..%d,%d clickable=%d scrollable=%d\n", i,
                           (int)focus_visible(o), (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2,
                           (int)lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE),
                           (int)lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE));
                }
            }
        }
        /* What the encoder's click does to whatever holds the focus. A press on the launcher opens a
         * tile; a press on a row of the page that was left is the same event delivered to a widget on a
         * page nobody can see, and the page name after it says which of the two happened. */
        if (getenv("HB_BACKFOCUS_PRESS")) {
            lv_obj_t *fp = lv_group_get_focused(g);
            if (fp) {
                lv_obj_send_event(fp, LV_EVENT_CLICKED, NULL);
                settle(400);
                printf("page after press: '%s'\n", hb_ui_current_app());
            }
        }
        lv_group_focus_next(g);
        settle(150);
        focus_report("focused after one turn", lv_group_get_focused(g));
        printf("group objects after: %u\n", (unsigned)lv_group_get_obj_count(g));
        if (getenv("HB_BACKFOCUS_DUMP")) dump("backfocus");   /* a frame only when asked, so a sweep run leaves none behind */
        return 0;
    }

    // "homebuild": Q525 closed's failing direction. The launcher is rebuilt on APP_CRASHED or PERM_DENIED
    // (hb_ui.c's event tick cleans s_home and calls hb_screen_home_build again), and the accessor Q524 closed's
    // repair needs is s_first_tile, assigned only when NULL. Build twice the way hb_ui does and say whether
    // the object the accessor names after the rebuild is one the toolkit still has.
    /* Q574: every page of the launcher, in numbers the checker can fail on. A launcher that draws fewer tiles than
     * the menu has, or a count with no key beside it, is the defect this row is about. */
    if (argc > 1 && !strcmp(argv[1], "homepages")) {
        lv_obj_t *box = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, lv_pct(100), H - HB_STRIP_H);
        lv_obj_set_y(box, HB_STRIP_H);
        hb_screen_home_build(box);
        printf("homepages page=%u pages=%u tiles=%u total=%u per_page=%u more_key=%s\n",
               (unsigned)hb_screen_home_page(), (unsigned)hb_screen_home_pages(),
               (unsigned)hb_screen_home_tiles(), (unsigned)hb_screen_home_total(),
               (unsigned)hb_screen_home_per_page(), hb_screen_home_more_key());
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "homebuild")) {
        lv_obj_t *box = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(box);
        lv_obj_set_size(box, lv_pct(100), H - HB_STRIP_H);
        lv_obj_set_y(box, HB_STRIP_H);
        hb_screen_home_build(box);
        lv_obj_t *first = hb_screen_home_first();
        printf("first build: first=%p valid=%d\n", (void *)first, first ? (int)lv_obj_is_valid(first) : 0);
        lv_obj_clean(box);
        hb_screen_home_build(box);
        lv_obj_t *again = hb_screen_home_first();
        const int valid = again ? (int)lv_obj_is_valid(again) : 0;
        int inside = 0;
        if (valid) {
            for (lv_obj_t *q = again; q; q = lv_obj_get_parent(q)) if (q == box) { inside = 1; break; }
        }
        printf("after rebuild: first=%p valid=%d in_the_new_launcher=%d\n", (void *)again, valid, inside);
        return 0;
    }

    // "presspath": does the switch's press become a CLICKED event on the object the encoder has focused? The whole
    // path is the device's: the HAL's poll (here from HB_TYPE), hb_reader_map, and the indevs hb_input_indev creates
    // for this board's profile. Nothing here sends CLICKED itself, which is the point - the probes that do prove the
    // widget works, not that a person can reach it.
    // "wifiwedge": A10's state, driven through the app's own lifecycle. A scan in flight when the app is left used to
    // leave the module's busy flag set for the rest of the boot, so the page that came back said SCANNING with nothing
    // running. The flag is set the way a running scan sets it, back leaves the app the way the person does, and the
    // word printed is the one the page would draw.
    // "csiwedge": A15's state, driven through the app's own lifecycle. CSI holds the radio and the capture bit; a stop
    // the interface refuses must leave both held and the page saying it is running, because both are still true.
    // "gpiowedge": A19's proof rule. The pin already sits at the level the press asks for, and the write fails - the
    // read-back agrees with the request while nothing was written, which is the state the old proof called proved.
    if (argc > 1 && !strcmp(argv[1], "gpiowedge")) {
        extern void hb_app_gpio_test_drive(int pin, int pending, bool *proved, int *result);
        bool proved = false;
        int result = 0;
        hb_app_gpio_test_drive(4, 1, &proved, &result);
        printf("proved=%d\nresult=%d\n", proved ? 1 : 0, result);
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "csiwedge")) {
        extern bool hb_app_csi_test_running(void);
        hb_ui_show_home();
        settle(200);
        hb_ui_open_app("csi");
        settle(200);
        printf("started=%d\nstarted_owner=%s\n", hb_app_csi_test_running() ? 1 : 0, hb_hal_radio_owner());
        setenv("HB_CSI_STOP_FAIL", "1", 1);
        hb_ui_back();
        settle(200);
        printf("running=%d\nowner=%s\n", hb_app_csi_test_running() ? 1 : 0, hb_hal_radio_owner());
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "wifiwedge")) {
        extern void hb_app_wifi_test_busy(bool busy);
        extern const char *hb_app_wifi_state_word(void);
        hb_ui_show_home();
        settle(200);
        hb_ui_open_app("wifi");
        settle(200);
        hb_app_wifi_test_busy(true);
        hb_ui_back();
        settle(200);
        hb_ui_open_app("wifi");
        settle(200);
        printf("state=%s\n", hb_app_wifi_state_word());
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "backlocked")) {
        /* Q668 closed: both directions, because the defect was a guard that answered a different question and only one of
         * these two cases can see that. A PIN is set in both. On the lock the frame must not change and the lock
         * must still be up; in a running app back must leave the app for the launcher, which is the case the old
         * guard broke - hb_lock_is_set() is true there too, so back returned early and the person was stuck. */
        hb_ui_show_home();
        settle(200);
        (void)hb_lock_set("1234");
        hb_ui_show_lock(false);
        settle(200);
        const uint32_t before = fb_hash();
        hb_ui_back();
        settle(200);
        printf("backlocked|case=lock|pin=%s|up=%s|frame=%s\n",
               hb_lock_is_set() ? "set" : "none", hb_ui_lock_is_up() ? "yes" : "no",
               fb_hash() == before ? "unchanged" : "changed");

        /* the same PIN, no lock page: an app is running and back has to work */
        hb_ui_unlock_done();
        settle(200);
        hb_ui_open_app("logs");
        settle(200);
        const char *was = hb_ui_current_app();
        char app_before[24];
        snprintf(app_before, sizeof app_before, "%s", was ? was : "");
        const uint32_t app_frame = fb_hash();
        hb_ui_back();
        settle(200);
        printf("backlocked|case=app|pin=%s|up=%s|before='%s'|after='%s'|frame=%s\n",
               hb_lock_is_set() ? "set" : "none", hb_ui_lock_is_up() ? "yes" : "no",
               app_before, hb_ui_current_app(),
               fb_hash() == app_frame ? "unchanged" : "changed");
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "hold")) {
        /* HOLD: press the encoder key for HB_HOLD_PRESS_MS and report what the page did.
         *
         * The short press must leave the page where it was and the hold must go back, because a back that fires on a
         * tap is worse than no back at all. On the lock (HB_HOLD_LOCKED=1) the hold must leave the lock showing: there
         * is no accessor for "the lock screen is up", but the launcher's first tile exists only on the launcher, so
         * its presence is the answer - if back fell through to home, the tile is there. */
        const bool locked = getenv("HB_HOLD_LOCKED") != NULL;
        hb_ui_show_home();
        settle(200);
        if (locked) {
            (void)hb_lock_set("1234");
            hb_ui_show_lock(false);
        } else {
            hb_ui_open_app("logs");
        }
        settle(200);
        hb_input_indev_init_for(hb_profile_by_id(getenv("HB_BOARD")));
        hb_input_indev_attach_group(hb_ui_group());
        char before[64];
        snprintf(before, sizeof before, "%s", hb_ui_current_app());
        const int press = getenv("HB_HOLD_PRESS_MS") ? atoi(getenv("HB_HOLD_PRESS_MS")) : 0;
        const uint32_t fb_before = fb_hash();
        settle(press + 400);
        printf("hold|press=%dms|locked=%s|before='%s'|after='%s'|frame=%s|indev=%s\n",
               press, locked ? "yes" : "no", before, hb_ui_current_app(),
               fb_hash() == fb_before ? "unchanged" : "changed", hb_input_indev_kind());
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "holdclass")) {
        /* The hold class, case 1: a press held down on a launcher tile while the launcher rebuilds inside the press's
         * own dispatch. The ring is parked on a tile that is not the first, the hold fires hb_ui_back() at HB_HOLD_MS,
         * hb_ui_show_home() cleans and rebuilds the launcher while the input device still holds the pressed tile, and
         * the release then lands on whatever took that tile's place. On the unfixed tree the first tile opens, which is
         * the page nobody pressed. The probe names the tile it parked on and the page that is up afterwards, so a
         * wrong park reads as a wrong park rather than as the defect. */
        const int park = getenv("HB_PARK") ? atoi(getenv("HB_PARK")) : 1;
        hb_ui_show_home();
        settle(200);
        hb_input_indev_init_for(hb_profile_by_id(getenv("HB_BOARD")));
        hb_input_indev_attach_group(hb_ui_group());
        lv_group_t *g = hb_ui_group();
        const uint32_t members = lv_group_get_obj_count(g);
        /* The park goes through the launcher's own first tile and then the ring, not through a group index: the group's
         * members are not the tiles (the first shape of this probe parked on index 1 on every board and found no tile
         * there), and a probe that cannot name where it parked reports the park, not the defect. */
        lv_obj_t *tgt = hb_screen_home_first();
        char parked[64];
        snprintf(parked, sizeof parked, "%s", tgt ? "first card" : "none");
        if (tgt) {
            lv_group_focus_obj(tgt);
            for (int k = 0; k < park; k++) {
                lv_group_focus_next(g);
                lv_obj_t *f = lv_group_get_focused(g);
                const bool first_card = f && f == hb_screen_home_first();
                printf("holdclass|step %d focused %s\n", k + 1, first_card ? "the first card" : "a card that is not the first");
                if (f) snprintf(parked, sizeof parked, "%s", first_card ? "first card" : "not the first card");
            }
        }
        settle(200);
        /* What the group actually holds, by index and label. The first run of this probe parked on index 1 and printed
         * parked='' on every index, because none of the group's four members is a tile by hb_tile_label() - the ring
         * was never on a tile, so the case could not happen and its silence said nothing about the tree. A probe that
         * cannot name where it parked reports the park, not the defect. */
        /* hb_tile_label() reads a tile_ctx_t from the object's user data, and the launcher's cards carry their own card
         * context instead, so it answers "" for a card that is a card. The identity check is against the launcher's own
         * first tile, which is the fact this case needs: the ring is on a tile, and it is not the first one. */
        for (uint32_t i = 0; i < members; i++) {
            lv_obj_t *m = lv_group_get_obj_by_index(g, i);
            printf("holdclass|member %u %s\n", (unsigned)i, m && m == hb_screen_home_first() ? "is the first card" : "is a group member");
        }
        printf("holdclass|board=%s|members=%u|park=%d|parked='%s'|before='%s'\n",
               getenv("HB_BOARD") ? getenv("HB_BOARD") : "?", (unsigned)members, park, parked, hb_ui_current_app());
        /* Past HB_HOLD_MS, so the gesture fires and the ring moves to the first card under the press, and the release
         * lands after it. HB_PARK_TRACE prints the poll where the ring moved and the poll where the press ended, because
         * "the release landed on the first card" is a claim about one poll and a probe that only prints the page
         * afterwards cannot tell a release that landed there from one that was cancelled before it got there. */
        extern int hb_input_indev_last_enc_state(void);
        extern int hb_input_indev_last_state(void);
        extern unsigned long hb_input_indev_reads(void);
        const bool trace = getenv("HB_PARK_TRACE") != NULL;
        /* The census, on the card the ring is about to land on: which event reaches it, and when. The three attempts at
         * cancelling the press all failed on this row, so the next question is not what to cancel but what the card
         * actually receives (Q724). */
        static ev_census_t hc_census;
        lv_obj_t *card0 = hb_screen_home_first();
        if (card0) lv_obj_add_event_cb(card0, census_cb, LV_EVENT_ALL, &hc_census);
        lv_obj_t *was = lv_group_get_focused(hb_ui_group());
        int was_state = -1;
        /* The stub's hold counts polls, not milliseconds, and the indev reads on its own period, so a 900 ms hold is
         * about 90 reads - several times 900 ms of frames. The loop runs past that on purpose: a loop that ends while
         * the press is still down cannot see a release at all, and an empty page afterwards would then read as a case
         * that does not happen. */
        for (int t = 0; t < 500; t++) {
            lv_tick_inc(10);
            lv_timer_handler();
            lv_obj_t *now = lv_group_get_focused(hb_ui_group());
            const int st = hb_input_indev_last_state();
            if (trace && (now != was || st != was_state || t % 20 == 0)) {
                printf("holdclass|t=%dms reads=%lu focused %s press=%d page='%s'\n", (t + 1) * 10,
                       hb_input_indev_reads(),
                       now && now == hb_screen_home_first() ? "the first card" : "a card that is not the first",
                       st, hb_ui_current_app());
            }
            was = now;
            was_state = st;
        }
        const char *after = hb_ui_current_app();
        printf("holdclass|after='%s'|indev=%s|reads=%lu\n", after, hb_input_indev_kind(),
               hb_input_indev_reads());
        printf("holdclass|the first card received: clicked=%d pressed=%d short_clicked=%d long_pressed=%d "
               "released=%d key=%d focused=%d other=%d, last=%s\n", hc_census.clicked, hc_census.pressed,
               hc_census.short_clicked, hc_census.long_pressed, hc_census.released, hc_census.key,
               hc_census.focused, hc_census.other, hc_census.last ? ev_name(hc_census.last) : "none");
        /* The hold gesture is the encoder's press and nothing else (hb_hold.h): on a keypad board HB_HOLD_PRESS_MS is a
         * KEY press on the focused card, so the card opening is the correct behaviour and not this case. The probe says
         * which board it is on rather than failing a board the gesture does not exist on. */
        const char *kind = hb_input_indev_kind();
        if (after[0] && kind && kind[0] == 'k') {
            printf("holdclass|NOT THIS CASE: the hold gesture is the encoder's press; on a keypad board this press "
                   "opened the card the ring was on ('%s'), which is what a press there must do\n", after);
            return 0;
        }
        if (after[0]) {
            /* The defect, dated: the press was on a card that is not the first, the ring moved to the first card under
             * it, and the release opened that card's app. Exit 1 so this can be a gate line rather than a printout
             * somebody has to read. */
            printf("holdclass|DEFECT: '%s' opened from a press on a card that was not the first\n", after);
            return 1;
        }
        return 0;
    }

    if (argc > 1 && !strcmp(argv[1], "presspath")) {
        /* Q554 closed follow-up: the census, not just a CLICKED count. The first run of this probe reported clicks=0 beside
         * opens=1 - a press that plainly worked and a counter that plainly did not count it - and a zero like that
         * reads as a defect to the next person. So every event the tile receives is counted, the one that arrived
         * last is named, and the tile object is re-fetched every tick: a redraw that replaces it would leave the
         * counter attached to an object nothing presses. */
        static ev_census_t census;
        /* The screen is built and settled BEFORE the indev is registered. The other order looks harmless and is
         * not: the indev's own timer runs inside lv_timer_handler, so the press is delivered during the settle,
         * before any counter is attached - which is exactly how this probe came to report clicks=0 beside a page
         * that had already opened. */
        hb_ui_show_home();
        settle(200);
        hb_input_indev_init_for(hb_profile_by_id(getenv("HB_BOARD")));
        hb_input_indev_attach_group(hb_ui_group());
        printf("presspath|indev=%s\n", hb_input_indev_kind());
        lv_obj_t *first = hb_screen_home_first();
        if (!first) { printf("presspath|no tile to focus\n"); return 0; }
        lv_group_focus_obj(first);
        lv_obj_add_event_cb(first, census_cb, LV_EVENT_ALL, &census);
        printf("presspath|focused='%s'\n", hb_tile_label(first));
        printf("presspath|page before the press='%s'\n", hb_ui_current_app());
        int opens = 0, replaced = 0;
        for (int i = 0; i < 80; i++) {
            lv_tick_inc(10);
            lv_timer_handler();
            lv_obj_t *now_tile = hb_screen_home_first();
            if (now_tile && now_tile != first) {
                /* The page redrew and built new tiles. Whatever the counter was attached to is gone, so it moves to
                 * the object the press will actually reach - and says it moved, because a silent re-attach would
                 * hide the very thing this probe is here to catch. */
                replaced++;
                first = now_tile;
                lv_group_focus_obj(first);
                lv_obj_add_event_cb(first, census_cb, LV_EVENT_ALL, &census);
            }
            static int was_open;
            const int now = hb_ui_current_app()[0] ? 1 : 0;
            if (now && !was_open) opens++;
            was_open = now;
        }
        {
            extern int hb_input_indev_last_enc_state(void);
            printf("presspath|clicks=%d opens=%d page='%s' encoder_reported_press=%s\n", census.clicked, opens,
                   hb_ui_current_app(), hb_input_indev_last_enc_state() ? "yes" : "no");
            printf("presspath|events on the tile: clicked=%d pressed=%d short_clicked=%d long_pressed=%d "
                   "released=%d key=%d focused=%d other=%d\n", census.clicked, census.pressed,
                   census.short_clicked, census.long_pressed, census.released, census.key, census.focused,
                   census.other);
            printf("presspath|last event on the tile=%s, tile objects replaced under the counter=%d\n",
                   census.last ? ev_name(census.last) : "none", replaced);
            if (opens && !census.clicked) {
                /* The page opened and no CLICKED arrived here. Say which object the press went to instead of
                 * leaving the zero beside a successful open: it is either a different event or a different
                 * object, and the next reader has to be told which. */
                lv_obj_t *foc = lv_group_get_focused(hb_ui_group());
                printf("presspath|the page opened with no CLICKED on this tile: last event=%s, focused object %s "
                       "the tile\n", census.last ? ev_name(census.last) : "none",
                       foc == first ? "is" : "is NOT");
            }
        }
        /* Q552 closed on the same path: with an application page up, the back control is in the cycle, so a press on it
         * must leave the page - on the encoder board through the press itself, not through a sent CLICKED. */
        if (argc > 2 && !strcmp(argv[2], "back") && hb_ui_back_object()) {
            /* Q771: the second press is asked for AFTER the back control holds the focus. It used to be asked for first,
             * so the press was delivered on the next poll with whatever held the focus at that moment - on a keypad board
             * that was the page the first press had just opened, and by the time back was focused the script was empty. */
            lv_group_focus_obj(hb_ui_back_object());
            /* Q771: the press is placed through the stub's runtime feed, which is read before the typed script, so it
             * arrives on the next poll - after the focus change - instead of being eaten by the page the first press
             * opened. hb_hal_input_init() re-feeds the same typed script and cannot place a press at a chosen moment. */
            hb_stub_rt_on();
            hb_stub_rt_key('\n');
            printf("presspath|back focused, in cycle=%s\n", hb_ui_back_in_group() ? "yes" : "no");
            for (int i = 0; i < 80; i++) {
                lv_tick_inc(10); lv_timer_handler();
            }
            printf("presspath|page after press on back='%s'\n", hb_ui_current_app());
            /* Q776: the press leaves a frame behind, so the page it reached is evidence and not only a line of text.
             * A press that reports the right page and draws the wrong one is the class this project keeps finding. */
            dump("presspath-back");
        }
        return 0;
    }

    // "noteprobe": Q483 closed. The mission page's NOTE press must record what the device observed, and must not record a
    // sentence about the operator's conduct that the device cannot know. The probe presses the button the page drew
    // and prints the body the page handed to the writer - the page's own act, not a string in the source. What this
    // does not prove is the bytes on the card: the writer is covered by host/tests/test_evidence.c.
    if (argc > 1 && !strcmp(argv[1], "noteprobe")) {
        extern void stub_evidence_set_count(size_t n);
        extern void stub_evidence_set_write_result(hb_result_t r);
        extern const char *stub_evidence_last_body(void);
        extern const char *stub_evidence_last_name(void);
        stub_evidence_set_count(0);
        stub_evidence_set_write_result(HB_OK);
        hb_ui_show_home();
        settle(80);
        hb_ui_open_app("mission");
        settle(240);
        extern lv_obj_t *hb_app_mission_evidence_button(void);
        lv_obj_t *btn = hb_app_mission_evidence_button();
        printf("noteprobe|note button: %s\n", btn ? "found" : "MISSING");
        for (int press = 1; btn && press <= 2; press++) {
            lv_obj_send_event(btn, LV_EVENT_CLICKED, NULL);
            settle(240);
            printf("noteprobe|press %d: file='%s' records=%u\n", press, stub_evidence_last_name(),
                   (unsigned)hb_evidence_count());
            printf("noteprobe|body of %s:\n%s\n", stub_evidence_last_name(), stub_evidence_last_body());
        }
        return 0;
    }

    // "shellprobe": item 2 of the 2026-12-10 order. A command that ran and a command that was refused are both
    // records in the evidence chain, and the dispatcher writes them, not the command. The probe opens the terminal,
    // presses the one chip the page draws (help, through run()) and types a word no command answers, then prints the
    // name and body the page handed the writer. Stub declared: hb_evidence_write is the harness stub, so this proves
    // what the page hands over and says nothing about the bytes on a card - test_evidence.c covers the writer.
    if (argc > 1 && !strcmp(argv[1], "shellprobe")) {
        extern void stub_evidence_set_count(size_t n);
        extern void stub_evidence_set_write_result(hb_result_t r);
        extern const char *stub_evidence_last_body(void);
        extern const char *stub_evidence_last_name(void);
        extern lv_obj_t *hb_app_terminal_input(void);
        stub_evidence_set_count(0);
        stub_evidence_set_write_result(HB_OK);
        hb_ui_show_home();
        settle(80);
        hb_ui_open_app("terminal");
        settle(240);
        lv_obj_t *ta = hb_app_terminal_input();
        printf("shellprobe|input field: %s\n", ta ? "found" : "MISSING");
        /* The chip is found by the word the page puts on it, not by its position in the tree: a button found by
         * position is a button found by a guess about the bar's layout. */
        lv_obj_t *chip = NULL;
        lv_obj_t *root = lv_scr_act();
        static lv_obj_t *stack[256];
        int sp = 0;
        stack[sp++] = root;
        while (sp > 0 && !chip) {
            lv_obj_t *o = stack[--sp];
            if (lv_obj_check_type(o, &lv_label_class)) {
                const char *t = lv_label_get_text(o);
                if (t && !strcmp(t, "COMMANDS")) chip = lv_obj_get_parent(o);
                continue;
            }
            for (uint32_t i = 0; i < lv_obj_get_child_cnt(o) && sp < 255; i++) stack[sp++] = lv_obj_get_child(o, i);
        }
        printf("shellprobe|command chip: %s\n", chip ? "found" : "MISSING");
        if (chip) {
            lv_obj_send_event(chip, LV_EVENT_CLICKED, NULL);
            settle(120);
            printf("shellprobe|run file='%s' records=%u\n", stub_evidence_last_name(),
                   (unsigned)hb_evidence_count());
            printf("shellprobe|run body: %s", stub_evidence_last_body());
        }
        if (ta) {
            lv_textarea_set_text(ta, "nope");
            lv_obj_send_event(ta, LV_EVENT_READY, NULL);
            settle(120);
            printf("shellprobe|refused file='%s' records=%u\n", stub_evidence_last_name(),
                   (unsigned)hb_evidence_count());
            printf("shellprobe|refused body: %s", stub_evidence_last_body());
        }
        return 0;
    }

    // "installprobe": Q482 closed. The mission page's TOKEN press must name the file it would install before it installs
    // anything, and the second press is the confirmation of that name. The token here is a fabricated file, so a
    // press that reaches the verifier and is refused is the proof the install was attempted - which is the moment
    // the name has to have been on the glass already.
    if (argc > 1 && !strcmp(argv[1], "installprobe")) {
        /* The mission page draws its action bar only when there is a card, so the probe brings one: a directory of
         * its own, mounted the way the host storage layer mounts one. */
        char card[96];
        snprintf(card, sizeof card, "/tmp/hb-installprobe-%d", (int)getpid());
        mkdir(card, 0777);
        setenv("HB_STORAGE_ROOT", card, 1);
        char dir[96], path[128];
        snprintf(dir, sizeof dir, "%s/inbox", hb_hal_storage_root());
        mkdir(dir, 0777);
        snprintf(path, sizeof path, "%s/token.qrt", dir);
        FILE *f = fopen(path, "wb");
        printf("token file: %s\n", f ? "written" : "COULD NOT WRITE");
        if (f) { fwrite("QRT1\n", 1, 5, f); fclose(f); }
        hb_ui_show_home();
        settle(80);
        hb_ui_open_app("mission");
        settle(260);
        printf("trust state: %d, storage root '%s', page '%s'\n", (int)hb_trust_state(),
               hb_hal_storage_root(), hb_ui_current_app());
        extern lv_obj_t *hb_app_mission_token_button(void);
        lv_obj_t *btn = hb_app_mission_token_button();
        printf("token button: %s%s\n", btn ? "found" : "MISSING",
               btn ? (lv_obj_has_flag(btn, LV_OBJ_FLAG_CLICKABLE) ? " clickable" : " NOT clickable") : "");
        /* Q591 closed: what this probe reads, and why it changed. It used to hold the button handle it found before the
         * loop and read the page's labels after each press - so a page that rebuilt itself left the second press on
         * a thrown-away object, and a refusal, a successful install and a page that navigated away all read the
         * same. It re-finds the button on every press, and it reports the OUTCOME: whether the press reached the
         * verifier at all (hb_scope_last_refusal(), which only the verifier writes), and how many times the gate
         * refused (hb_gate_refusals(), which a press that never got that far increments). The page's own sentence
         * is printed beside them, because the refusal has to be readable - but it is not what the press is judged
         * by. */
        /* The card write needs the NFC bit, and a probe that models an owner at the device models the device where
         * the bit was granted - without it the allow direction is refused for a reason that has nothing to do with
         * the press. */
        if (getenv("HB_PRESENCE")) hb_perm_grant(HB_PERM_HW_NFC);
        for (int press = 1; press <= 2; press++) {
            lv_obj_t *b = hb_app_mission_token_button();
            const unsigned long refusals_before = (unsigned long)hb_gate_refusals();
            if (b) lv_obj_send_event(b, LV_EVENT_CLICKED, NULL);
            settle(260);
            const char *verifier = hb_scope_last_refusal();
            const unsigned long refusals_after = (unsigned long)hb_gate_refusals();
            const char *named = find_text_containing(lv_screen_active(), "Press TOKEN again");
            const char *owner = find_text_containing(lv_screen_active(), "has an owner");
            printf("press %d: button=%s named=%s verifier='%s' gate_refused=%ld owner_said=%s\n", press,
                   b ? "found" : "MISSING", named ? "yes" : "no", verifier ? verifier : "",
                   (long)(refusals_after - refusals_before), owner ? "yes" : "no");
            if (getenv("HB_INSTALL_DUMP")) dump_labels(lv_screen_active(), 0);
        }
        return 0;
    }

    // "axesstale": Q526 closed's failing direction. An application page sets the axes band's words; a page that refuses
    // to start hides the band. The accessor the layout record reads must answer empty for a hidden band, so a
    // refused page cannot be recorded as carrying the previous page's line.
    if (argc > 1 && !strcmp(argv[1], "axesstale")) {
        const hb_app_t *a = hb_app_find("wifi");
        if (a && a->perms) hb_perm_grant(a->perms);
        hb_ui_show_home();
        settle(100);
        hb_ui_open_app("wifi");
        settle(220);
        printf("axes after the application page: '%s'\n", hb_ui_app_axes_want());
        hb_ui_show_home();
        settle(100);
        /* The harness fixture the refusal page is drawn through: a result injected into hb_ui_open_app, which is
         * the same path a launch that fails takes. */
        setenv("HB_FORCE_REFUSAL", "-22", 1);
        hb_ui_open_app("ble");
        settle(220);
        printf("axes after the refused page: '%s'\n", hb_ui_app_axes_want());
        /* A page that draws no axes row at all, entered from one that did: the accessor must not still name the
         * application page's line. */
        hb_ui_show_settings();
        settle(220);
        printf("axes after the settings page: '%s'\n", hb_ui_app_axes_want());
        return 0;
    }

    // "objcost": the inventory a restructuring plan needs, measured rather than read. For each page the screen
    // tree, the objects a person can see, and how many of them the encoder's cycle holds - plus the same three
    // for every registered application page. This is not a check and asserts nothing; it is the cost side of
    // the page graph, taken through the objects the frames are drawn from.
    if (argc > 1 && !strcmp(argv[1], "objcost")) {
        hb_apps_register_all();
        /* The application pages first: the lock page is deleted by the unlock path rather than hidden, so
         * measuring it before them would leave it on the screen and every later count would carry it. */
        hb_ui_show_home();
        settle(120);
        for (size_t i = 0; i < hb_app_count(); i++) {
            const hb_app_t *a = hb_app_at(i);
            if (!a || !a->id) continue;
            hb_ui_show_home();
            settle(80);
            hb_ui_open_app(a->id);
            settle(220);
            char label[80];
            snprintf(label, sizeof label, "app:%s%s", a->id,
                     hb_caps_app_available(a->id) ? "" : "(unavailable)");
            page_cost(label);
            if (argc > 2 && !strcmp(argv[2], "graph")) {
                /* The exits an application page has: the back control, whether the cycle can reach it, and
                 * whether a person can see it in this frame. */
                printf("  exits back_control=%s in_cycle=%s visible=%s on_glass=%d where='%s'\n",
                       hb_ui_back_object() ? "yes" : "no", hb_ui_back_in_group() ? "yes" : "no",
                       hb_ui_back_object() && focus_visible(hb_ui_back_object()) ? "yes" : "NO",
                       hb_ui_back_controls(), hb_ui_back_where());
            }
        }
        static const struct { const char *what; int kind; } PAGES[] = {
            { "home", 0 }, { "settings", 1 }, { "caps", 2 }, { "lock", 3 },
        };
        for (size_t i = 0; i < sizeof PAGES / sizeof PAGES[0]; i++) {
            switch (PAGES[i].kind) {
            case 0: hb_ui_show_home(); break;
            case 1: hb_ui_show_settings(); break;
            case 2: hb_ui_show_caps(); break;
            case 3: hb_ui_show_lock(false); break;
            }
            settle(200);
            page_cost(PAGES[i].what);
            if (PAGES[i].kind != 3)
                printf("  exits back_control=%s visible=%s on_glass=%d where='%s' in_cycle=%s\n",
                       hb_ui_back_object() ? "yes" : "no",
                       hb_ui_back_object() && focus_visible(hb_ui_back_object()) ? "yes" : "NO",
                       hb_ui_back_controls(), hb_ui_back_where(),
                       hb_ui_back_in_group() ? "yes" : "no");
        }
        return 0;
    }

    // "backprobe <app>": Q552 closed. Open an application page and drive the group the way a knob does - turn to
    // the last object in the cycle and press it - so the question "can a person leave this page with no
    // touch screen" is measured through LVGL's own key path rather than read off the source. The back
    // control is added to the group after the page's own rows, so the last object in the cycle is it.
    if (argc > 2 && !strcmp(argv[1], "backprobe")) {
        hb_ui_show_home();
        hb_ui_open_app(argv[2]);
        settle(200);
        lv_group_t *g = hb_ui_group();
        const uint32_t n = g ? lv_group_get_obj_count(g) : 0;
        printf("app page '%s': group objects %u, back control in the cycle: %s\n",
               hb_ui_current_app(), (unsigned)n, hb_ui_back_in_group() ? "yes" : "no");
        if (g && hb_ui_back_in_group()) {
            lv_group_focus_obj(hb_ui_back_object());
            settle(120);
            /* What the encoder indev sends on release, the same call the launcher's press uses above. */
            lv_obj_send_event(hb_ui_back_object(), LV_EVENT_CLICKED, NULL);
            settle(250);
        }
        printf("after pressing the back control: page '%s'\n", hb_ui_current_app());
        return 0;
    }

    // "focus N": drive the launcher the way an encoder does - LVGL's own key
    // path, the same one the indev calls - so the frames prove that a person can
    // move the cursor and open an app, not merely that a tile was drawn.
    if (argc > 1 && !strcmp(argv[1], "focus")) {
        int n = argc > 2 ? atoi(argv[2]) : 0;
        lv_group_t *g = hb_ui_group();
        printf("group objects: %u\n", (unsigned)lv_group_get_obj_count(g));
        // A detent is what lv_indev does with LV_KEY_NEXT: move the group's focus.
        for (int i = 0; i < n; i++) lv_group_focus_next(g);
        settle(200);
        lv_obj_t *f = lv_group_get_focused(g);
        lv_area_t a = { 0 };
        if (f) lv_obj_get_coords(f, &a);
        printf("focused after %d turns: '%s' at %d,%d..%d,%d\n", n, hb_tile_label(f),
               (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2);
        char name[64];
        snprintf(name, sizeof name, "focus-%d", n);
        dump(name);
        if (argc > 3 && !strcmp(argv[3], "open")) {
            // What the encoder indev sends on release. LVGL owns the key-to-click
            // mapping; this proves the launcher acts on it.
            lv_obj_send_event(f, LV_EVENT_CLICKED, NULL);
            settle(700);
            printf("page after ENTER: %s\n", hb_ui_current_app());
            snprintf(name, sizeof name, "focus-%d-open", n);
            dump(name);
        }
        return 0;
    }

    /* Q769: a caller that names a scene got the whole sweep. check_input_model.py runs "./render 07-settings" for each
     * board and reads the frame; the name was ignored, all 32 scenes rendered, and the exit code carried whichever other
     * scene failed - so the checker was told "the render for cardputer 07-settings exited 1" about a scene that had
     * drawn correctly. A named scene now renders alone, and the sweep is what you get when no scene is named. */
    const char *only = (argc > 1 && argv[1][0] != '-') ? argv[1] : NULL;
    if (only) {
        bool known = false;
        for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++)
            if (!strcmp(SCENES[i].name, only)) { known = true; break; }
        if (!known) {
            fprintf(stderr, "render: no scene named %s; ./render scenes lists them\n", only);
            return 2;
        }
    }
    // Each scene runs in its own process so a crash in one screen still leaves
    // the others rendered.
    int failed = 0;
    for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++) {
        if (only && strcmp(SCENES[i].name, only)) continue;
        /* Q: a scene's own stdout was discarded. The child leaves with _exit(0) below, which does not flush
         * stdio, so every line a scene printed disappeared when the harness's output was a pipe - and a checker
         * reading a scene's evidence read nothing, which is why check_wifi_mode.py reads the `app` command
         * instead of a scene. The parent flushes before the fork so the children do not each inherit and re-emit
         * the parent's buffer, and the child flushes before _exit so its own lines are out. _exit stays: this
         * process must not run the parent's atexit handlers per scene. */
        fflush(NULL);
        pid_t pid = fork();
        if (pid == 0) {
            /* The knob has to be in the environment before the device state is read, and the harness reads it once
             * in the parent, so a scene that only set the variable here would draw the state it inherited. hb_sys_init
             * is a full re-read of every figure, so the child asks again and the frame is a frame of the state the
             * scene names. */
            if (SCENES[i].knob) {
                /* NAME=VALUE pairs, comma separated, so one scene can name more than one state. */
                char knobs[128];
                snprintf(knobs, sizeof knobs, "%s", SCENES[i].knob);
                for (char *k = strtok(knobs, ","); k; k = strtok(NULL, ",")) {
                    char *eq = strchr(k, '=');
                    if (eq) { *eq = 0; setenv(k, eq + 1, 1); }
                    else setenv(k, "1", 1);
                }
            }
            /* Q598 closed: the parent read the device before the fork, and the knob above was set after that read, so the
             * child asks again - every figure, past the 1 Hz throttle - before it draws. Without this a scene that
             * names a state the parent was not in draws the parent's state: 07-settings-nostorage drew the strip's
             * FAT tag while the record said storage absent. */
            /* A scene that names HB_HOLD_RADIO takes the radio for its own frame, after its knobs are in the
             * environment and before the page that reads the radio is built. */
            hold_radio_from_env();
            /* An app whose launch needs the operator's confirmation cannot be drawn without it, and the frame that
             * would prove the page exists is the frame that has to carry the arming. HB_ARM names the app; the
             * arming is the app's own call, not a bypass of it. */
            if (getenv("HB_ARM")) hb_app_arm(getenv("HB_ARM"));
            hb_sys_reread();
            /* A frame drawn with the harness's scope key says so, and says it before the frame exists. The key is a
             * credential: a frame that carries its authority without naming it cannot be told from one that got its
             * authority some other way, and the record is the only place that difference can live. Opt-in, because a
             * page that reads NO SCOPE and a page that reads a range are two different pages and both get drawn. */
            if (getenv("HB_SCOPE_TOKEN")) {
                if (install_scope_token(getenv("HB_SCOPE_TOKEN"))) {
                    printf("scope=fixture|scene=%s|file=%s\n", SCENES[i].name, getenv("HB_SCOPE_TOKEN"));
                    s_authority_source = "fixture";
                    snprintf(s_authority_scope, sizeof s_authority_scope, "%s", hb_scope_current()->cidr);
                }
                else
                    printf("scope=none|scene=%s|refused=%s\n", SCENES[i].name, hb_scope_last_refusal());
            }
            if (SCENES[i].state) {
                const page_state_t *ps = find_page_state(SCENES[i].state);
                if (!ps) {
                    printf("FAIL scene '%s' names state '%s' and the harness has no row for it\n",
                           SCENES[i].name, SCENES[i].state);
                    failed++;
                } else {
                    printf("state entered|scene=%s|on_device=\"%s\"\n", ps->name, ps->on_device);
                    ps->enter();
                }
            } else if (SCENES[i].intro) {
                if (SCENES[i].fixture) setenv("HB_BOOT_FAIL", SCENES[i].fixture, 1);
                hb_ui_boot();
                settle(150);
                hb_screen_boot_force_stage(SCENES[i].intro);
                settle(250);
            } else if (SCENES[i].caps) {
                if (!strcmp(SCENES[i].caps, "list")) hb_ui_show_caps();
                else hb_ui_show_claim(SCENES[i].caps);
            } else if (SCENES[i].settings) hb_ui_show_settings();
            else if (SCENES[i].app) {
                /* The permissions the app declares, for the frame: a scene is a picture of a page that was allowed to
                 * open, and an app refused its own permission draws a refusal page under the scene's name. */
                {
                    const hb_app_t *sa = hb_app_find(SCENES[i].app);
                    if (sa && sa->perms) hb_perm_grant(sa->perms);
                }
                if (SCENES[i].force) {
                    char code[16];
                    snprintf(code, sizeof code, "%d", SCENES[i].force);
                    setenv("HB_FORCE_REFUSAL", code, 1);
                }
                if (SCENES[i].app[0] == '\x01') {
                    /* Q626 closed: the fixture builds where an app's view builds. Built on the screen root it
                     * drew over the page already up, so the frame held the home screen's MORE cell and the
                     * fixture's row value in the same pixels, and 90-body-handoff's group held five objects
                     * rather than the body. A frame with two pages in it is evidence about neither. */
                    lv_obj_t *ws = hb_ui_app_page_begin();
                    if (!ws) {
                        printf("FAIL scene '%s' names a fixture and the app page has no workspace to build in\n",
                               SCENES[i].name);
                        failed++;
                    } else if (SCENES[i].app[1] == 'h') scene_handoff(ws);
                    else scene_body_only(ws);
                    /* Rule 30, the owner's clause: a fixture must assert that it opened the scene it names. Both
                     * fixtures build a body, so a fixture with no body after its own build did not build. */
                    if (hb_app_body_last() == NULL) {
                        printf("FAIL scene '%s' names a fixture and built no body - the page on the frame is not the "
                               "page the line will name\n", SCENES[i].name);
                        failed++;
                    }
                }
                else {
                    /* HB_SCENE_FIXTURE asks for the app's fixture content in a scene, the way the `app` command gets it.
                     * A scene that renders a listing or a log needs content to draw, and without this the pages whose
                     * content is the fixture could only be framed by the command, which is not what the sweep reads. */
                    if (getenv("HB_SCENE_FIXTURE")) app_fixture(SCENES[i].app);
                    hb_ui_open_app(SCENES[i].app);
                    /* Rule 30: a scene that names an app has to be the page that app opened. A name no app answers
                     * leaves the previous page up, and the frame then reports that page under this scene's name - which
                     * is exactly how 91-body-only measured the home screen for two runs. */
                    if (strcmp(hb_ui_current_app(), SCENES[i].app) != 0) {
                        printf("FAIL scene '%s' names app '%s' and the page that drew is '%s'\n", SCENES[i].name,
                               SCENES[i].app, hb_ui_current_app());
                        failed++;
                    }
                }
            }
            /* A scene that names rows presses them here, on the page it just opened, so a state that only exists after a
             * press is a frame of its own. */
            if (SCENES[i].press) press_rows(SCENES[i].press, SCENES[i].name);
            /* Q460 closed: the control surface is created once the page it types into exists, so the keys are not eaten by
             * the transition that opens it. The surface is the one the board's manifest declares, read from the
             * generated table: the harness is built for the safe profile and told which board it is drawing, so a
             * second copy of the manifests here would be the drift this tree keeps fixing. */
            if (getenv("HB_TYPE")) {
                hb_input_indev_init_for(hb_profile_by_id(getenv("HB_BOARD")));
                hb_input_indev_attach_group(hb_ui_group());
            }
            // With the chart fixture on, give the signal trace a few polls to fill.
            settle(getenv("HB_FAKE_APS") ? 2600 : 600);
            if (getenv("HB_DRIVE")) drive_probe(SCENES[i].name);
            /* A fixture is not an application frame, and the record has to say so: 90-body-handoff and 91-body-only
             * are built by this harness and by no app, and one of them exists precisely because the product cannot
             * show a page with no chrome. Filed as "app", the record made check_back demand a back control on the two
             * pages that were built to have none - five boards failing on one fixture defect. The kind is the
             * harness's fact, not the checker's guess. */
            s_shell = SCENES[i].state ? (find_page_state(SCENES[i].state) ? find_page_state(SCENES[i].state)->kind : "launcher")
                     : (SCENES[i].app && SCENES[i].app[0] == '\x01') ? "fixture"
                     : SCENES[i].app ? "app"
                     : SCENES[i].intro ? "boot"
                     : SCENES[i].settings ? "settings"
                     : SCENES[i].caps ? "caps" : "launcher";
            /* HB_GEOM: the box tree behind a scene's frame, for the question a frame record cannot answer - which box
             * clips what. The app path has had it since Q457; a scene that is a frame of a page needs the same view. */
            if (getenv("HB_GEOM")) {
                geom_tree(lv_screen_active(), 0);
                /* The app page lives on its own screen, so the tree above is the launcher's. The body and the panel
                 * around it are the boxes a frame's hidden count is measured against, and only their numbers say
                 * which one clips. */
                lv_obj_t *bd = hb_app_body_last();
                if (bd) {
                    lv_area_t ba, pa;
                    lv_obj_get_coords(bd, &ba);
                    lv_obj_get_coords(lv_obj_get_parent(bd), &pa);
                    fprintf(stderr, "geom: panel %d..%d body %d..%d (h %d) first %d hidden %d surface %s\n",
                            (int)pa.y1, (int)pa.y2, (int)ba.y1, (int)ba.y2, (int)lv_obj_get_height(bd),
                            (int)lv_obj_get_height(lv_obj_get_child(bd, 0)), hb_app_hidden_px(),
                            hb_app_hidden_surface());
                    /* Every ancestor of the body, with what it can scroll and how far: a bar is drawn by one of
                     * these boxes, and until the line says which one can move, "there is a bar" and "there is
                     * something below" are two different claims that look identical on a frame. scroll_bottom is
                     * positive when content extends past the box and negative when the box has room to spare, so
                     * a box with nothing below reads negative here and a bar drawn over it is telling a story. */
                    for (lv_obj_t *a = bd; a && a != lv_screen_active(); a = lv_obj_get_parent(a)) {
                        lv_area_t ar;
                        lv_obj_get_coords(a, &ar);
                        fprintf(stderr, "geom-scroll: box %d..%d h %d scroll_top %d scroll_bottom %d scrollable %s\n",
                                (int)ar.y1, (int)ar.y2, (int)lv_area_get_height(&ar),
                                (int)lv_obj_get_scroll_top(a), (int)lv_obj_get_scroll_bottom(a),
                                lv_obj_has_flag(a, LV_OBJ_FLAG_SCROLLABLE) ? "yes" : "no");
                    }
                }
            } else {
                /* Q884: a launcher scene. The home page was built once at init, before this scene's knobs were in
                 * the environment, so a scene that names a page drew page one under its own name. Rebuild it here,
                 * after the knob and after hb_sys_reread, so the frame is the page the scene names. */
                hb_ui_home_rebuild();
            }
            dump(SCENES[i].name);
            fflush(NULL);
            _exit(0);
        }
        int st = 0;
        waitpid(pid, &st, 0);
        /* Q256: the child's exit status is its report, and the sweep reads this process's. dump() refuses a
         * frame with exit(3) - a normal exit - so WIFEXITED alone counted a refused frame as a rendered one,
         * and a crash printed to stdout, which the sweep discards. Eight frames went missing from an armed
         * run and no line said so. Both go to stderr now, with the scene and its code, and the run fails. */
        if (!WIFEXITED(st)) {
            fprintf(stderr, "scene %s: died on signal %d\n", SCENES[i].name, WTERMSIG(st));
            failed++;
        } else if (WEXITSTATUS(st) != 0) {
            fprintf(stderr, "scene %s: exited %d\n", SCENES[i].name, WEXITSTATUS(st));
            failed++;
        }
    }
    if (failed) {
        fprintf(stderr, "scenes: %d of %zu failed\n", failed, sizeof(SCENES) / sizeof(SCENES[0]));
        return 1;
    }
    /* Q265 closed: the shed order is a policy, and nothing tested it - no board's bar is narrow enough to reach the
     * last steps of the order, so it could be written either way and every frame would look the same. This
     * walks the bar from its full width down to 160 px taken away and asserts the one property the order
     * exists to keep: the bluetooth glyph never survives while the wifi glyph is gone. */
    if (getenv("HB_STRIP_ORDER_CHECK")) {
        int fails = 0;
        int one_alive = 0;   /* widths where exactly one glyph survived: the only ones the property can fail on */
        for (int px = 0; px <= 160; px += 4) {
            char v[16];
            snprintf(v, sizeof v, "%d", px);
            setenv("HB_STRIP_SQUEEZE", v, 1);
            hb_strip_refit();
            const bool wifi = hb_strip_item_visible("wifi");
            const bool ble = hb_strip_item_visible("ble");
            if (wifi != ble) one_alive++;
            if (ble && !wifi) {
                fprintf(stderr,
                        "render: strip order: with %d px taken away the bar keeps ble and has dropped wifi\n",
                        px);
                fails++;
            }
        }
        unsetenv("HB_STRIP_SQUEEZE");
        hb_strip_refit();
        /* a closed finding: the row's closure line is owner_hidden=1 at the final full-width refit, and this walk is the only
         * path in the tree that gets there - the bar has to be squeezed far enough to reach the compact step and
         * then be put back. With no radio held the mark is hidden by state, and the restore must not clear it;
         * a bar with a radio held shows the mark, so this says it skipped rather than counting that as a pass. */
        {
            const char *radio = hb_hal_radio_owner();
            int oh = -1, oc = -1;
            hb_strip_owner_state(&oh, &oc);
            if (radio && radio[0]) {
                printf("strip owner: skipped - a radio is held (%s), so the mark is shown by state\n", radio);
            } else if (oh != 1) {
                fprintf(stderr,
                        "render: strip owner: at the final full-width refit the owner mark is not hidden "
                        "(owner_hidden=%d compacted=%d) on a bar with no radio held\n", oh, oc);
                return 6;
            } else {
                printf("strip owner: ok - hidden at the final full-width refit with no radio held\n");
            }
        }
        if (fails) return 5;
        /* A board whose bar hides both glyphs before either can survive cannot fail this property, and
         * counting that as a pass is the sweep lying about how many checks it ran. */
        if (!one_alive) {
            printf("strip order: skipped - this board's bar hides both glyphs before either one survives\n");
        } else {
            printf("strip order: ok - one glyph survived at %d widths, and it was never ble alone\n",
                   one_alive);
        }
    }
    return 0;
}
