#include <ctype.h>
#include "hb_ui.h"
#include "hb_event.h"
#include "hb_apps.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_app.h"
#include "hb_log.h"
#include "hb_sys.h"
#include "hb_screens.h"
#include "hb_display.h"
#include "hb_lock.h"
#include "hb_input_indev.h"
#include "hb_claims.h"
#include "hb_config.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static lv_obj_t *s_root, *s_bar, *s_content, *s_home, *s_app, *s_settings, *s_lock;
/* Q314: the lock screen opened for setting is a page the person came to from Settings, so that is
 * where it returns them - and the row they tapped now reads what they changed it to. */
static bool s_lock_from_settings;
static lv_obj_t *s_caps;        // the capability register page
static lv_obj_t *s_cur_page;    // which page is up, so back() knows where to go
static bool s_caps_detail;      // the register page is showing one claim, not the list

// The recovery page exists only after a boot that was not verified.
static lv_obj_t *s_recovery;
static lv_obj_t *s_boot;        // the boot page, so the shell can tell it from a page nobody hosted
static lv_group_t *s_group;
static lv_obj_t *s_app_title, *s_app_chip, *s_app_axes, *s_app_workspace, *s_app_actions, *s_app_activity;
/* Set by a screen that wants its own string in the top bar instead of the app's name; NULL means the app's name. */
static const char *s_app_title_override;
static lv_obj_t *s_hdr_row1, *s_hdr_row2, *s_hdr_axrow;
static int s_activity_lines;
static lv_obj_t *s_app_header;
static uint32_t s_app_chip_col = HB_C_TXT2;

// Chrome heights, derived, in one place.
//
// Every band on the app page is a function of the line boxes of the faces it
// holds, never a number that happened to fit the board it was written on. The
// constants that used to live here (34 / 60 / 84 / 40 / 66) were measured once,
// on one board, and then spent on all of them; on a 240x240 panel they added up
// to more than the panel and the content region was handed one pixel to explain
// itself in.
//
// When the derived bands do not fit, one band gives something up, by decision and
// in this order (D87): the activity strip first, because it repeats what the
// evidence case already holds; then the header's axes line, which folds from two
// rows to one of abbreviations; then the action bar's padding, never its buttons.
// The content region is never the band that gives.
#define HB_STATUS_PAD_V       8
#define HB_HEADER_ROW_GAP     2
#define HB_HEADER_ROW_PAD_V   7
#define HB_CHIP_ROW_PAD_V     3
#define HB_AXES_ROW_PAD_V     2
#define HB_AXES_PAD_H         4
#define HB_AXES_GAP           8
#define HB_AXES_SPACER_W      8
#define HB_BUTTON_PAD_V      10
#define HB_ACTIVITY_PAD_V     8
#define HB_ACTIVITY_ROW_GAP   2
#define HB_ACTIVITY_LINES_MAX 2
#define HB_CONTENT_MIN_LINES  4
#define HB_HEADER_WIDE_MIN   260

static char s_cur_app[HB_ID_LEN];
static lv_timer_t *s_tick;

static void opa_anim_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void x_anim_cb(void *var, int32_t v)
{
    lv_obj_set_style_translate_x((lv_obj_t *)var, v, 0);
}

/* The pages there are, in one place. page_show() walks this list to show one and hide the rest, and
 * every overlay that has to hide "every page" walks the same list. It used to be an array literal in
 * page_show() and three hand-written hide lines in hb_ui_show_lock() plus one in hb_ui_boot(): a
 * fifth page would have been drawn by the launcher and left visible under the lock screen and the
 * boot page, and no sweep rule can see that class of defect. Now it cannot be added and missed. */
#define HB_UI_PAGE_COUNT 4
static void pages_all(lv_obj_t **out)
{
    out[0] = s_home;
    out[1] = s_app;
    out[2] = s_settings;
    out[3] = s_caps;
}

static void hide_all_pages(void)
{
    lv_obj_t *p[HB_UI_PAGE_COUNT];
    pages_all(p);
    for (int i = 0; i < HB_UI_PAGE_COUNT; i++)
        if (p[i]) lv_obj_add_flag(p[i], LV_OBJ_FLAG_HIDDEN);
}

/* Q706: a page placed on the active screen is hosted, and the shell is the only thing that removes it.
 *
 * A sheet page covers the whole panel, so it is built on the screen above the app's own page rather than inside the
 * workspace the shell hands a view. That page had no owner: nothing deleted it when it was left, so its row stayed in
 * the input group, the ring walked an object nobody could see, and the next screen inherited both. Two pages had the
 * shape - the terminal's and the console's - and the cost was measured three screens later: the eight refused scenes,
 * which are in the register as Q704.
 *
 * The rule is one call and one teardown: a page registers here when it is built, the shell deletes every hosted page
 * before it shows one of its own, and the delete hook is the only way a hosted page is removed - LVGL takes a deleted
 * object out of its group, so the page's members leave the ring with it. A page that draws itself on the screen and
 * never registers is not hosted: the shell removes it on the next transition and counts it, so the omission is a
 * failed run rather than a leak nobody sees. */
#define HB_UI_HOSTED_MAX 4
static lv_obj_t *s_hosted[HB_UI_HOSTED_MAX];
static int s_hosted_n;
static int s_hosted_refused;

static void hosted_delete_cb(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    for (int i = 0; i < s_hosted_n; i++) {
        if (s_hosted[i] == o) { s_hosted[i] = s_hosted[--s_hosted_n]; break; }
    }
    /* The page that is leaving may have asked for edit mode, and nothing else takes it back: an encoder in an editing
     * group changes the focused object's value instead of moving focus, so the dial stops navigating on the next page.
     * This is the lock's own teardown, applied to every hosted page instead of to one pad. */
    if (hb_ui_group()) lv_group_set_editing(hb_ui_group(), false);
}

static void hb_ui_page_register(lv_obj_t *page)
{
    if (!page) return;
    for (int i = 0; i < s_hosted_n; i++) if (s_hosted[i] == page) return;
    if (s_hosted_n >= HB_UI_HOSTED_MAX) {
        HB_LOGW("ui", "no room to host another page: this one is not hosted");
        s_hosted_refused++;
        return;
    }
    lv_obj_add_event_cb(page, hosted_delete_cb, LV_EVENT_DELETE, NULL);
    s_hosted[s_hosted_n++] = page;
}

/* A hosted page is removed at the start of a transition, never after a build. The first cut of this deleted them from
 * page_show(), which runs after the page has been built: the BLE page registered and was deleted in the same call, its
 * frame came out empty on three boards, and three apps looked broken. Every removal site is an entry point that is
 * about to leave a page - open_app, show_home, settings, caps, the lock overlay and boot - and none of them is a
 * drawing function. */
/* D147: the role an object plays, declared where the object is created. An exception keyed on a class describes the
 * widget kit ("obj inside obj" excuses everything), and one keyed on a frame describes a place not to look; only a
 * declared role describes the object. The table is small and it fails safe: a role that cannot be recorded is a role
 * the rules do not see, which reads as a finding rather than as a pass. */
#define HB_ROLE_MAX 192
static struct { lv_obj_t *o; const char *role; } s_roles[HB_ROLE_MAX];
static int s_role_n;

void hb_ui_role(lv_obj_t *o, const char *role)
{
    if (!o || !role || !role[0]) return;
    for (int i = 0; i < s_role_n; i++) {
        if (s_roles[i].o == o) { s_roles[i].role = role; return; }
    }
    if (s_role_n < HB_ROLE_MAX) { s_roles[s_role_n].o = o; s_roles[s_role_n].role = role; s_role_n++; }
}

const char *hb_ui_role_of(const lv_obj_t *o)
{
    if (!o) return NULL;
    for (int i = 0; i < s_role_n; i++) {
        if (s_roles[i].o == o) return s_roles[i].role;
    }
    return NULL;
}

lv_obj_t *hb_ui_page_begin(void)
{
    /* D149: a page is a child of the page host, not a sibling of it on the screen. It used to be created on the
     * screen at the strip's height, which made it a second full-panel container next to s_content - and the overlap
     * rule's biggest finding, 437 pairs a frame, was those two stacked over each other. */
    lv_obj_t *host = s_content ? s_content : lv_screen_active();
    lv_obj_t *pg = lv_obj_create(host);
    if (!pg) return NULL;
    lv_obj_remove_style_all(pg);
    lv_obj_set_pos(pg, 0, 0);
    lv_obj_set_size(pg, lv_pct(100), lv_pct(100));
    lv_obj_clear_flag(pg, LV_OBJ_FLAG_SCROLLABLE);
    /* The band's statics belong to the page that set them. A launcher page opened after an app page carried that app's
     * sentence and its reserved row into the frame record, which is how band-drawn came to read a band on the home
     * page of every board. */
    hb_sheet_say_clear();
    hb_ui_page_register(pg);
    return pg;
}


/* Every hosted page goes. Anything else on the screen that is not one of the shell's own is a page the shell was never
 * told about: it cannot stay, and it is counted, because a page nobody hosted is a page nobody can remove later. */
static void hosted_end(void)
{
    while (s_hosted_n > 0) {
        lv_obj_t *pg = s_hosted[s_hosted_n - 1];
        s_hosted_n--;
        if (pg) lv_obj_del(pg);
    }
    lv_obj_t *known[HB_UI_PAGE_COUNT];
    pages_all(known);
    lv_obj_t *scr = lv_screen_active();
    for (uint32_t i = lv_obj_get_child_count(scr); i > 0; i--) {
        lv_obj_t *c = lv_obj_get_child(scr, (int32_t)(i - 1));
        if (!c) continue;
        /* s_content is the column every one of the shell's pages lives in, so it is the shell's even though it is not
         * in pages_all: a sweep that took it for a page deleted the launcher, the app page and the settings page with
         * it. */
        bool mine = (c == s_bar || c == s_content || c == s_lock || c == s_recovery || c == s_boot);
        for (int k = 0; k < HB_UI_PAGE_COUNT && !mine; k++) if (known[k] == c) mine = true;
        if (mine) continue;
        s_hosted_refused++;
        HB_LOGW("ui", "a page on the active screen was never hosted: removed");
        lv_obj_del(c);
    }
}

/* Item 10: is there an on-glass back control on the page this frame shows, and where. The app header's icon is
 * the only one in the tree, it is built once when the UI is created, and on a 135 px panel the header is not
 * drawn at all - so the honest question is not "how many were built" (a count taken at build time describes the
 * init, not the frame) but "is the one that exists on screen in this frame". */
/* Item 10: a back control marks itself, and the count is taken by walking the screen that is up. One stored
 * pointer described the last control built rather than the control on the glass: on a panel with no header the
 * header's own control was built last, invisible, and it answered zero for a frame that had a visible one. */
/* USER_1 marks the status bar's right cluster and USER_3/USER_4 the strip's shed and row-list children, so the
 * back control takes the one user flag left rather than sharing a marker with a widget that is not a control. */
#define HB_BACK_TAG LV_OBJ_FLAG_USER_2
static void back_cb(lv_event_t *e);

/* The ring is shown by the control's own focus events, so there is never a mark on a control that does not hold the
 * focus, and never a focused control with no mark. */
static void back_focus_cb(lv_event_t *e)
{
    lv_obj_t *ring = (lv_obj_t *)lv_event_get_user_data(e);
    if (!ring) return;
    if (lv_event_get_code(e) == LV_EVENT_FOCUSED) lv_obj_clear_flag(ring, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(ring, LV_OBJ_FLAG_HIDDEN);
}

/* Item 10: the one place a back control is built, so the container can differ by panel while the control, its
 * callback and what the record says about it stay the same. */
static lv_obj_t *hb_ui_back_control(lv_obj_t *parent, int size, const char *where)
{
    lv_obj_t *b = hb_icon(parent, HB_ICON_BACK, size, HB_C_TXT2);
    if (!b) return NULL;
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, back_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(b, HB_BACK_TAG);
    lv_obj_set_user_data(b, (void *)(where ? where : ""));
    /* The focus state has to be visible on the frame, and it has to hug the control. A border on the icon itself
     * draws around the icon's box, which on the strip is 24 px tall inside a 13 px bar and sits at y -5, so its
     * top edge is off the screen and what a person sees is two vertical accent lines flanking the bar. The ring is
     * its own small object inside the visible part of the icon instead: it is shown when the control takes focus
     * and hidden when it loses it, so exactly one mark is on the glass and it is on the control. */
    lv_obj_t *ring = lv_obj_create(b);
    lv_obj_remove_style_all(ring);
    lv_obj_set_size(ring, 15, 11);
    lv_obj_set_pos(ring, 4, 6);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(ring, 1, 0);
    lv_obj_set_style_border_color(ring, hb_hex(HB_C_BLUE), 0);
    lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(ring, 2, 0);
    lv_obj_add_flag(ring, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(b, back_focus_cb, LV_EVENT_FOCUSED, ring);
    lv_obj_add_event_cb(b, back_focus_cb, LV_EVENT_DEFOCUSED, ring);
    return b;
}

/* Visible through its ancestors, not by its own flag: the header exists on every board, but on a 135 px panel it
 * is not drawn, and on the launcher the whole app page is hidden. A control that reports itself present inside a
 * hidden page is the same defect as a sink that reports itself bound while drawing nothing. */
static int back_walk(lv_obj_t *o, const char **where)
{
    if (!o) return 0;
    int n = 0;
    if (lv_obj_has_flag(o, HB_BACK_TAG) && lv_obj_is_visible(o)) {
        n = 1;
        if (where) *where = (const char *)lv_obj_get_user_data(o);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) n += back_walk(lv_obj_get_child(o, (int32_t)i), where);
    return n;
}

int hb_ui_back_controls(void) { return back_walk(lv_screen_active(), NULL); }
const char *hb_ui_back_where(void)
{
    const char *w = NULL;
    back_walk(lv_screen_active(), &w);
    return w ? w : "";
}

/* Q552 closed: the back control is an icon in the page header with a CLICKED callback, which a touch panel can
 * press and an encoder cannot reach - it was never in the group, and no key on any board is read as Back.
 * On a board with no touch that left an application page with no exit at all. The control joins the group
 * for as long as the application page is the page on screen, so the dial can reach it and press it like any
 * other control; on the launcher and the other pages it stays out of the cycle, where a Back that goes
 * nowhere would only be one more stop. */
static bool s_back_in_group;
/* A page that asked for the app chrome to be hidden keeps it hidden while it is the page on screen: showing a page
 * clears its hidden flag, and that is what put the BLE app's own header and body under the sheet's page. */
static bool s_chrome_hidden;
static lv_obj_t *s_back_obj;   /* the control the group holds, whichever one it is */

static lv_obj_t *tagged_back(lv_obj_t *root)
{
    if (!root) return NULL;
    if (lv_obj_has_flag(root, HB_BACK_TAG)) return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); i++) {
        lv_obj_t *f = tagged_back(lv_obj_get_child(root, (int32_t)i));
        if (f) return f;
    }
    return NULL;
}

static void back_in_group_set(lv_obj_t *o)
{
    lv_group_t *g = hb_ui_group();
    if (!g) return;
    /* The control a page redraws is a new object every time, and the one held here is the one the redraw deleted: a
     * pointer to freed memory answers lv_obj_get_group() with whatever the freed block still holds. Asked, not assumed,
     * because the Wi-Fi page's poll rebuild is exactly that case and it crashed the renderer once the page started
     * holding its own back control. */
    if (s_back_obj && !lv_obj_is_valid(s_back_obj)) s_back_obj = NULL;
    if (s_back_obj == o) return;
    if (s_back_obj && lv_obj_get_group(s_back_obj) == g) lv_group_remove_obj(s_back_obj);
    s_back_obj = o;
    if (o && lv_obj_get_group(o) != g) lv_group_add_obj(g, o);
    s_back_in_group = o != NULL;

}

/* The page's own back control: a visible back control on the screen that is neither chrome chevron. Walked rather
 * than looked up through one parent, because a sheet page is built on the screen above the app's own page, and asking
 * the app page alone found only the header chevron the page was hiding. */
static lv_obj_t *page_own_back(lv_obj_t *root, lv_obj_t *a, lv_obj_t *b)
{
    if (!root) return NULL;
    if (lv_obj_has_flag(root, HB_BACK_TAG) && lv_obj_is_visible(root) && root != a && root != b) return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); i++) {
        lv_obj_t *f = page_own_back(lv_obj_get_child(root, (int32_t)i), a, b);
        if (f) return f;
    }
    return NULL;
}

static void back_follow_page(lv_obj_t *page)
{
    /* A page that draws its own back control is the page's back. The chrome's chevron would be a second control for
     * the same job on the same glass, and two of them is what check_back fails on - the BLE page showed exactly that,
     * because the page is built while the app opens and the shell shows its chrome afterwards, so a hide asked for by
     * the page was undone a moment later. The rule is asked of the page here, where every page passes, instead of
     * being a hide call each page has to place at the right moment: what a page draws decides, not when it asked. */
    lv_obj_t *own = page ? page_own_back(page, tagged_back(s_bar), tagged_back(s_app_header)) : NULL;
    /* A sheet page covers the whole panel, so it is built on the screen above the app's own page rather than inside
     * it. Walking the app page alone therefore found nothing on a page that draws its own back row, and the strip
     * chevron the page had just hidden came back on the frame as a second control: the sub-GHz page counted two, the
     * BLE page one, and the difference was only that the BLE page happened to redraw itself once more after this ran.
     * When the page on screen is the app, the whole screen is the app's frame, so look there before deciding the page
     * has no back of its own. The other pages are hidden by the time this runs, and the walk asks for a visible
     * control, so a hidden page's back cannot be mistaken for this one's. */
    if (!own && page == s_app) own = page_own_back(lv_screen_active(), tagged_back(s_bar), tagged_back(s_app_header));
    const bool page_has_back = own != NULL;
    if (s_bar) {
        lv_obj_t *sb = tagged_back(s_bar);
        if (sb) {
            if (page == s_home || page_has_back) lv_obj_add_flag(sb, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_clear_flag(sb, LV_OBJ_FLAG_HIDDEN);
        }
    }
    /* The page header's chevron is chrome too, and on a page that draws its own back row it is a second control for
     * the same job. It is hidden here rather than left to the page's own chrome hide, because showing the app page
     * clears the hidden flag on the page it shows, which is what put the chevron back on the BLE frame. */
    lv_obj_t *hc = tagged_back(s_app_header);
    if (page_has_back) {
        if (hc && hc != own) lv_obj_add_flag(hc, LV_OBJ_FLAG_HIDDEN);
        back_in_group_set(own);
        return;
    }
    if (hc) lv_obj_clear_flag(hc, LV_OBJ_FLAG_HIDDEN);
    /* Q638: the back the group holds is whichever one the person can actually see. On the boards with a page header
     * that is the header's chevron; on the boards without one the shell's back is the strip chevron, and it used to
     * stay out of the group, so a press could not land on it and the drawn control was one that does not work. */
    lv_obj_t *b = tagged_back(s_app_header);
    if (!b || !lv_obj_is_visible(b)) b = s_bar ? tagged_back(s_bar) : NULL;
    if (!b) { back_in_group_set(NULL); return; }
    if (page == s_app) {
        /* Membership is asked of the object, not remembered in a flag: a page that rebuilds its header after the
         * shell has shown it makes a new chevron, and a flag that said "already in" left that new control outside
         * the group. Measured on app-recon, the one page in the tree that rebuilt its header: the control was
         * drawn at 'header' and no press could land on it. */
        back_in_group_set(b);
    } else {
        back_in_group_set(NULL);
    }
}

/* Q552 closed: the control and whether it is in the cycle, so a harness can focus it the way a knob would and a
 * checker can ask the question without knowing the tag.
 *
 * Q776: the answer is the control the cycle holds, not the header's chevron. On a page that draws its own back row the
 * chevron is hidden and the page's control is the one in the group, so a caller asking for "the back control" was handed
 * an object no press can reach - and lv_group_focus_obj on an object outside the group does nothing at all, which is
 * why a press aimed at back left the page where it was on the keypad boards while the same press won the race on the
 * rotary ones. The flag beside it was remembered rather than asked, so it could say "in the group" about a control that
 * was not: both answer from the object now. */
lv_obj_t *hb_ui_back_object(void) { return s_back_obj ? s_back_obj : tagged_back(s_app_header); }
bool hb_ui_back_in_group(void)
{
    lv_group_t *g = hb_ui_group();
    return g != NULL && s_back_obj != NULL && lv_obj_get_group(s_back_obj) == g;
}

/* Q614: whether an object is a back control. The reach rule compares the objects a press can reach with the chrome on
 * the page, and it can only compare like with like: a back control that is drawn but not in the group is not one of the
 * things a press can land on, and counting it as chrome made the rule demand two reachable objects where the page had
 * one. This is the predicate the frame record uses to count the chrome that is actually in the cycle. */
bool hb_ui_is_back(const lv_obj_t *o) { return o != NULL && lv_obj_has_flag(o, HB_BACK_TAG); }

static void group_drop_below(lv_obj_t *page);
/* Q524 closed's other half. The rule above drops the page that is being left; this one drops what is not on the glass
 * at all, which is what the launcher's tiles were on every app page: twelve objects under a hidden page, first in the
 * ring, so a turn walked rows nobody could see before it reached the page's own first object. The sheet's pages do not
 * hang off s_app - they are built on the screen, beside it - so no ancestry test can tell the launcher's tiles from
 * theirs; visibility can. It also decides the page turn: the shell hands a turn up only when the ring is on the
 * group's edge, and with twelve invisible members ahead of it, it never was. The driven line said so: five presses on
 * the Sub-GHz page, seq=f,f,f,f,f, turned=0. */
static void group_drop_hidden(void)
{
    lv_group_t *g = hb_ui_group();
    if (!g) return;
    for (uint32_t i = lv_group_get_obj_count(g); i > 0; i--) {
        lv_obj_t *o = lv_group_get_obj_by_index(g, i - 1);
        if (!o) continue;
        bool hidden = false;
        for (lv_obj_t *q = o; q; q = lv_obj_get_parent(q)) {
            if (lv_obj_has_flag(q, LV_OBJ_FLAG_HIDDEN)) { hidden = true; break; }
        }
        if (hidden) {
            lv_group_remove_obj(o);
        }
    }
}

static void page_join_members(lv_obj_t *page);

static void page_show(lv_obj_t *page)
{
    /* Q712: the lock's word is the lock's. Every other page says what the scope says. */
    if (page != s_lock) hb_status_bar_word(NULL);
    /* Q706: hosted pages are removed at the start of a transition, not here. A page is hosted while the page that
     * opened it is being built, and page_show() runs after that build - deleting it here removed the page that had
     * just been drawn (the BLE page registered and was deleted in the same call, and the frame after it was empty). */
    /* Entering Settings is a new visit, and a revealed credential does not survive it. This is the one
     * place every entry goes through - the launcher's row, the return from the lock overlay - so the rule
     * is written once and no caller has to remember it. */
    if (page == s_settings) hb_settings_forget_reveal();
    /* Q707: the ring carries this page's rows only while this page is the one on the glass. */
    if (page == s_settings) hb_settings_group_enter();
    else hb_settings_group_leave();
    /* Edit mode belongs to the page that asked for it. The terminal puts the shared group in edit mode so its
     * input field takes characters, and nothing took it back: an encoder in an editing group changes the
     * focused object's value instead of moving focus, so after one visit to the terminal the dial stopped
     * navigating. A page that needs edit mode asks again when it is built. HB_UI_KEEP_EDITING turns this off
     * so editing_proof.sh can show its second direction on a real run. */
    if (page != s_app && !getenv("HB_UI_KEEP_EDITING") && hb_ui_group()) lv_group_set_editing(hb_ui_group(), false);
    const int motion = (int)hb_config_get_i32("motion", 1);
    const uint32_t dur = motion ? 170 : 0;
    lv_obj_t *pages[HB_UI_PAGE_COUNT];
    pages_all(pages);
    s_cur_page = page;
    back_follow_page(page);
    for (int i = 0; i < HB_UI_PAGE_COUNT; i++) {
        if (!pages[i]) continue;
        if (pages[i] == page) {
            /* A page that hid the app chrome keeps it hidden: the sheet's page is drawn above the app's own page,
             * and showing the app page again would put its header and body back underneath it. */
            if (!(pages[i] == s_app && s_chrome_hidden)) {
                lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
                /* Q711: the page being shown takes its objects back into the cycle, after they were given up when it
                 * was hidden. The order is the build's own, which is the order the group held them in before. */
                page_join_members(pages[i]);
            }
            lv_obj_set_style_opa(pages[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_translate_x(pages[i], 18, 0);
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, pages[i]);
            lv_anim_set_time(&a, dur);
            lv_anim_set_exec_cb(&a, opa_anim_cb);
            lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
            lv_anim_start(&a);
            lv_anim_t b;
            lv_anim_init(&b);
            lv_anim_set_var(&b, pages[i]);
            lv_anim_set_time(&b, dur);
            lv_anim_set_exec_cb(&b, x_anim_cb);
            lv_anim_set_values(&b, 18, 0);
            lv_anim_start(&b);
        } else {
            lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
            /* Q711: a page nobody can see is not a page the encoder can reach. This is the same rule Q524 gave the app
             * page's Back, applied to every page at the one moment a page stops being the one on the glass. */
            group_drop_below(pages[i]);
        }
    }
    // The launcher now draws its own header, pillar rail and footer through the
    // toolkit, so the shared status band, the content container and the dock are
    // hidden while it is up. App and settings pages keep the old chrome until
    // they are rebuilt the same way.
    bool home = (page == s_home);
    if (s_bar) {
        /* The strip is one component and every page carries it, the launcher included: the launcher
         * used to hide this one and draw its own, which meant two strip objects in the tree and a
         * singleton that pointed at whichever was built last. The page below starts at the strip's
         * height instead. */
        (void)home;
        lv_obj_clear_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_content) {
        if (home) lv_obj_add_flag(s_content, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(s_content, LV_OBJ_FLAG_HIDDEN);
    }
    /* The page's back control is chosen when the page is on the glass, not while it is being built: a page built from
     * the launcher is a child of a content container that is still hidden, so the control it drew was not visible yet
     * when back_follow_page looked above, and the group kept the chrome chevron the page had just hidden - the Wi-Fi,
     * BLE and recon pages recorded one drawn back control at "footer" and in_group 0 on all five boards. The container
     * is visible by the line above, so the same question has the page's own answer now. Asked of the application page
     * only: the other pages' membership is settled by their own builds, and re-asking for the launcher moved the ring
     * onto its footer cell and shifted what every scene after it drew. */
    if (page == s_app) back_follow_page(page);
}

/* Q524 closed: a page nobody can see is not a page the encoder can reach. The launcher's tiles go into the group when the
 * launcher is built and an app page's rows when the page is built; hiding the page took neither out, and LVGL
 * refocuses on deletion, not on hiding. So after Back the group still held a row of the page that was left: no cursor
 * on the launcher, TURN walking invisible rows, and the first press swallowed by a row of the page behind. Everything
 * under the page that is leaving comes out of the group, and the launcher's first live tile takes the focus back. */
static void group_drop_below(lv_obj_t *page)
{
    lv_group_t *g = hb_ui_group();
    if (!g || !page) return;
    for (uint32_t i = lv_group_get_obj_count(g); i > 0; i--) {
        lv_obj_t *o = lv_group_get_obj_by_index(g, i - 1);
        if (!o) continue;
        for (lv_obj_t *p = o; p; p = lv_obj_get_parent(p)) {
            if (p == page) {
                lv_group_remove_obj(o); break;
            }
        }
    }
}

/* Q711: a page that is built while it is hidden puts its buttons into the input group anyway, and the group is what the
 * encoder and the keypad walk. s_settings is created, marked HIDDEN and then built (hb_ui_init), so from boot the cycle
 * held eight ON/OFF toggles and a SET button that no person could see - a press on the launcher could land on a settings
 * row behind it. The count said so on every board (13 objects, 4 visible, identical for every app opened and closed) and
 * the membership is now the page's own visibility: a page that is hidden gives its objects back to the cycle, and a page
 * that is shown takes them, in the order the build made them. App pages are left alone - hb_apps_ui owns their order and
 * puts the body before the page's actions, which a tree walk would not reproduce. */
static void page_join_members(lv_obj_t *page)
{
    lv_group_t *g = hb_ui_group();
    /* The launcher is built while it is visible and its build owns its membership: joining its chrome here would put the
     * header and footer into the cycle for the first time, which is a different change from the one this is for. */
    if (!g || !page || page == s_app || page == s_home) return;
    const uint32_t n = lv_obj_get_child_count(page);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(page, (int32_t)i);
        if (!c || lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_group(c) == NULL) lv_group_add_obj(g, c);
        page_join_members(c);
    }
}

void hb_ui_show_home(void)
{
    /* The launcher page is not rebuilt when an app closes onto it, so the band's statics still held the app page's
     * sentence and row: the home frame on every board reported a band it does not draw, carrying the Wi-Fi page's
     * "Passive scan. Nothing is transmitted." (band-drawn, state-14). Cleared on the way back, where the app page stops
     * being the page on the glass. */
    hb_sheet_say_clear();
    /* Leaving by Home is leaving the app, so it is stopped here and every caller
     * gets the same teardown: the home control, Back, the recovery page and the
     * boot path all land here. Without it the app's timers kept running after its
     * widgets were freed, the radio it held was never released (Q60), and its
     * slot stayed RUNNING so the next tap rebuilt it on top of itself (Q61 closed). */
    if (s_cur_app[0]) {
        hb_app_stop(s_cur_app);
        s_cur_app[0] = 0;
    }
    hb_app_set_foreground(NULL);
    if (s_recovery) lv_obj_add_flag(s_recovery, LV_OBJ_FLAG_HIDDEN);
    s_cur_app[0] = 0;
    s_caps_detail = false;
    /* Q706: a hosted page belongs to the page that is being left. */
    hosted_end();
    if (s_app) group_drop_below(s_app);
    page_show(s_home);
    /* Q706: the ring comes back with the launcher, not only the cursor. Opening an app drops the hidden tiles out of
     * the group (Q524), so after Back there was no member to focus and the dial moved nothing at all until the
     * launcher happened to be rebuilt. Asked of the tile the launcher names, rather than remembered in a flag. */
    {
        lv_group_t *g0 = hb_ui_group();
        lv_obj_t *t0 = hb_screen_home_first();
        if (g0 && t0 && lv_obj_get_group(t0) != g0) hb_ui_rebuild_home();
    }
    /* Q524 closed: the cursor comes back with the launcher, not with the next turn of the encoder. Q525 closed: the accessor
     * names a tile of the current build, which is why it is read here and not kept. */
    lv_obj_t *first = hb_screen_home_first();
    lv_group_t *g = hb_ui_group();
    /* Q776: the launcher's tiles are taken out of the cycle while an app page is up - group_drop_hidden removes every
     * object with a hidden ancestor, and the launcher is hidden behind the page - and nothing put them back, because the
     * launcher's build owns its membership and the build does not run again. So Back landed on a launcher with an empty
     * ring: on a knob-only board the knob had nothing to turn and the person had no visible place to be. The tiles come
     * back with the page, in the order the launcher made them. */
    if (first && g) {
        lv_obj_t *holder = lv_obj_get_parent(first);
        if (holder) {
            const uint32_t n = lv_obj_get_child_count(holder);
            for (uint32_t i = 0; i < n; i++) {
                lv_obj_t *c = lv_obj_get_child(holder, (int32_t)i);
                if (!c || lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
                if (lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_group(c) == NULL) lv_group_add_obj(g, c);
            }
        }
    }
    if (first && g) {
        /* Focusing leaves the group in navigation mode, which is what this wants - except that page_show() has just
         * decided the editing flag (and the harness can hold it on with HB_UI_KEEP_EDITING to prove the reset is what
         * the editing gate measures). The flag is put back as page_show left it, so the focus does not silently
         * become a second reset that gate cannot see. */
        const bool editing = lv_group_get_editing(g);
        /* The ring moves to the first card. A press still down is bound to the card it started on, so it ends here
         * rather than arriving on the card the ring lands on as a RELEASED/CLICKED pair with no PRESSED before it. */
        if (lv_group_get_focused(g) != first) hb_input_indev_cancel_press();
        lv_group_focus_obj(first);
        if (editing) lv_group_set_editing(g, true);
    }
}

/* The capability register. Both entry points build the page from the register on
 * every visit rather than caching a copy: a claim's state is derived, and a
 * cached screen would be the second place it could be wrong. */
/* The largest edge a page may end on without slicing a line.
 *
 * A row is one thing: a container that does not fit contributes nothing, so it
 * moves to the next screen whole rather than being halved. A paragraph is not: a
 * label that straddles the edge ends on its last whole line, so the frame never
 * shows a slice of one. */
static int32_t snap_edge(lv_obj_t *o, int32_t limit, int32_t origin_y);

/* A box that is too short for its own children is a defect, not a boundary: the
 * height was measured before the text it holds was set, so a two-line note sits in
 * a one-line box and the second line is drawn over the frame edge. Let such a box
 * size itself to its content instead, deepest first. */
static void fit_boxes(lv_obj_t *o)
{
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        fit_boxes(c);
        if (lv_obj_check_type(c, &lv_label_class)) {
            // A label shorter than one of its own line boxes draws a clipped line
            // whatever is above it. The height was measured before the text was
            // set; let it size itself.
            const lv_font_t *f = lv_obj_get_style_text_font(c, LV_PART_MAIN);
            if (f && lv_obj_get_height(c) < f->line_height) {

                // A stated number, not LV_SIZE_CONTENT: inside a flex column the
                // content size resolves to the box it is already in and changes
                // nothing, which is how a 9 px box kept a 15 px line.
                lv_obj_set_height(c, f->line_height);
                lv_obj_update_layout(c);
            }
            continue;
        }
        const uint32_t kn = lv_obj_get_child_count(c);
        if (!kn) continue;
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_SCROLLABLE) &&
            (lv_obj_get_scroll_dir(c) & LV_DIR_VER)) continue;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        int32_t kid_bot = 0;
        for (uint32_t k = 0; k < kn; k++) {
            lv_obj_t *g = lv_obj_get_child(c, k);
            if (lv_obj_has_flag(g, LV_OBJ_FLAG_HIDDEN)) continue;
            lv_area_t ga;
            lv_obj_get_coords(g, &ga);
            if (ga.y2 > kid_bot) kid_bot = ga.y2;
        }
        if (kid_bot > a.y2) {
            // An explicit number, for the same reason as the label: inside a flex
            // column LV_SIZE_CONTENT resolves to the box the item already has.
            const int32_t need = kid_bot - a.y1 + 1
                                 + (int32_t)lv_obj_get_style_pad_bottom(c, 0);
            // A panel that was given flex_grow 1 is squeezed by whatever the box
            // above it gives up, and its rows are cut by the squeeze. It takes the
            // height its own rows need instead.
            lv_obj_set_flex_grow(c, 0);
            lv_obj_set_height(c, (lv_coord_t)need);
            lv_obj_update_layout(c);
        }
    }
}

/* A box inside the page can clip its own content too, and a section that ends
 * mid-line shows a half line just as plainly as a page that does. Same rule,
 * applied to every box that clips: end it on a whole row or a whole line. */
static void snap_clipped(lv_obj_t *o)
{
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        const uint32_t kn = lv_obj_get_child_count(c);
        if (!kn) continue;
        // Only a box that scrolls clips its content by design. A row that clips
        // its own children is a layout defect in that row, and cutting it here
        // would hide the defect behind a tidy edge instead of showing it.
        if (!lv_obj_has_flag(c, LV_OBJ_FLAG_SCROLLABLE)) continue;
        if (!(lv_obj_get_scroll_dir(c) & LV_DIR_VER)) continue;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        int32_t kid_bot = 0;
        for (uint32_t k = 0; k < kn; k++) {
            lv_obj_t *g = lv_obj_get_child(c, k);
            if (lv_obj_has_flag(g, LV_OBJ_FLAG_HIDDEN)) continue;
            lv_area_t ga;
            lv_obj_get_coords(g, &ga);
            if (ga.y2 > kid_bot) kid_bot = ga.y2;
        }
        if (kid_bot > a.y2) {
            const int32_t pad_t = (int32_t)lv_obj_get_style_pad_top(c, 0);
            const int32_t content = lv_obj_get_content_height(c);
            const int32_t edge = content > 0 ? snap_edge(c, content, a.y1 + pad_t) : 0;
            if (edge > 0 && edge < content) {
                lv_obj_set_height(c, (lv_coord_t)(edge + pad_t));
                lv_obj_update_layout(c);
            }
        }
        snap_clipped(c);
    }
}

/* End a page's visible box on a whole row or a whole line, and leave the rest to
 * the scroll bar. The height is reset first so a second visit measures the whole
 * page again instead of the page the last visit left behind. */
void hb_ui_snap_page(lv_obj_t *page)
{
    if (!page) return;
    lv_obj_set_height(page, lv_pct(100));
    lv_obj_update_layout(page);
    lv_area_t pa;
    lv_obj_get_coords(page, &pa);
    const int32_t pad_t = (int32_t)lv_obj_get_style_pad_top(page, 0);
    // The bottom padding is not a boundary a page can end on: it is dead space at
    // the foot of a page that scrolls, and treating it as the limit moved a row
    // that would have fitted whole to the next screen, leaving an empty region.
    const int32_t content = (int32_t)lv_obj_get_height(page) - pad_t;
    if (content <= 0) return;
    // Does anything inside run past the content region? The bottom padding is
    // part of the box but not of the content, so a page whose text overflows the
    // content area is still drawn into that padding and clipped by the box edge
    // instead of the content edge, which is what shows half a line at the bottom.
    bool overflow = false;
    const uint32_t n = lv_obj_get_child_count(page);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(page, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t ca;
        lv_obj_get_coords(c, &ca);
        if (ca.y2 + 1 - (pa.y1 + pad_t) > content) { overflow = true; break; }
    }
    if (!overflow) { snap_clipped(page); return; }
    int32_t edge = snap_edge(page, content, pa.y1 + pad_t);
    if (edge <= 0) edge = 0;
    // edge is exclusive, so this ends the box on the last whole row or line and
    // drops the bottom padding with it: the padding would show the next line's top.
    lv_obj_set_height(page, (lv_coord_t)(edge + pad_t));
    lv_obj_update_layout(page);
    fit_boxes(page);
    lv_obj_update_layout(page);
    snap_clipped(page);
}

void hb_ui_show_caps(void)
{
    /* Q706: the page that is leaving is removed before this one is shown. */
    hosted_end();
    if (!s_caps) return;
    s_caps_detail = false;
    lv_obj_clean(s_caps);
    hb_screen_caps_build(s_caps);
    page_show(s_caps);
    hb_ui_snap_page(s_caps);
}

void hb_ui_show_claim(const char *claim_id)
{
    if (!s_caps) return;
    lv_obj_clean(s_caps);
    hb_screen_caps_detail_build(s_caps, hb_claim_by_id(claim_id));
    s_caps_detail = true;
    page_show(s_caps);
    hb_ui_snap_page(s_caps);
}

void hb_ui_show_settings(void)
{
    /* Q706: the page that is leaving is removed before this one is shown. */
    hosted_end();
    page_show(s_settings);
    hb_ui_refresh_settings();
}

#ifdef HB_HOST_BUILD
lv_obj_t *hb_ui_settings_page(void) { return s_settings; }
#endif

// The recovery page is not one of the app pages: it exists only when the boot
// decision was not verified, it is built fresh each time so the reason is the
// one the verifier just gave, and any key or tap leaves it for the launcher.
static void recovery_continue_cb(lv_event_t *e)
{
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_CLICKED || c == LV_EVENT_KEY || c == LV_EVENT_PRESSED) hb_ui_show_home();
}

void hb_ui_show_recovery(hb_boot_state_t st, const char *why)
{
    hb_app_set_foreground(NULL);
    if (!s_recovery) {
        s_recovery = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(s_recovery);
        lv_obj_set_size(s_recovery, lv_pct(100), lv_pct(100));
        lv_obj_add_flag(s_recovery, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_recovery, recovery_continue_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(s_recovery, recovery_continue_cb, LV_EVENT_KEY, NULL);
    }
    lv_obj_clean(s_recovery);
    hb_screen_recovery_build(s_recovery, st, why);
    if (s_home) lv_obj_add_flag(s_home, LV_OBJ_FLAG_HIDDEN);
    if (s_settings) lv_obj_add_flag(s_settings, LV_OBJ_FLAG_HIDDEN);
    if (s_content) lv_obj_add_flag(s_content, LV_OBJ_FLAG_HIDDEN);
    if (s_bar) lv_obj_add_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_recovery, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_recovery);
    snprintf(s_cur_app, sizeof s_cur_app, "recovery");
}

void hb_ui_after_boot(void)
{
    char why[160];
    hb_boot_state_t st = hb_boot_trust_state(why, sizeof why);
    // One predicate decides, and it is the console's (Q13): a board with no manifest is
    // a development board and boots to the launcher, not to a stop screen.
    if (!hb_boot_requires_recovery(st)) hb_ui_show_home();
    else hb_ui_show_recovery(st, why);
}

/* Q668 closed: is the lock page the one on the glass? This is the state the back guard needs, and the tree did not have
 * it - the hold probe's own comment said so in words ("there is no accessor for the lock screen is up") and used the
 * launcher tile's presence as a proxy. s_lock exists exactly while the lock overlay does: hb_ui_show_lock builds it
 * and hb_ui_unlock_done deletes it, so the pointer is the page's own answer rather than a second flag that could
 * disagree with it. */
bool hb_ui_lock_is_up(void) { return s_lock != NULL; }

void hb_ui_back(void)
{
    /* Q724's instrument, the other half: a hold that goes back says so, and a hold that opens a tile instead is
     * visible by the absence of this line. */
#ifdef QAREEN_SIM_TRACE
    fprintf(stderr, "back|page=%s\n", s_cur_app[0] ? s_cur_app : "(launcher)");
#endif
    /* Q581 closed with the wrong predicate. The guard it added asked hb_lock_is_set() - "a PIN exists in NVS" -
     * which is true on every page once a person sets a PIN, so back returned early everywhere: inside a running app,
     * on the capability list, and for the HOLD gesture that reaches this function. A user who set a PIN could not
     * leave an application, which is worse than having no lock at all (Q668 closed). The question back has to ask is
     * whether the lock page is the visible page, because that is the one screen whose back has no meaning. */
    if (hb_ui_lock_is_up()) return;
    // Back from a claim detail is the list it came from, not the launcher: the
    // list is where a reader is going next.
    if (s_cur_page == s_caps) {
        if (s_caps_detail) hb_ui_show_caps();
        else hb_ui_show_home();
        return;
    }
    if (s_cur_app[0]) {
        hb_app_stop(s_cur_app);
        s_cur_app[0] = 0;
    }
    hb_ui_show_home();
}

/* Tapping the verdict chip on an app page opens the claim behind it. The chip is
 * already the register's one word for that app; this makes it the way in. */
static void app_chip_cb(lv_event_t *e)
{
    (void)e;
    if (!s_cur_app[0]) return;
    const char *cid = hb_claim_for_app(s_cur_app);
    if (cid) hb_ui_show_claim(cid);
}

/* Panels inside an app workspace are written with heights chosen per screen.
   When the sum exceeds the workspace the panel would spill over the activity
   strip, so clamp the children to the space that actually exists. */
// Which header the panel can hold. Three variants, chosen from the panel size
// rather than from a guess: a wide panel takes the verdict beside the title; a
// narrow one puts the verdict on its own line; and a short one (a 135 px
// Cardputer) has no header at all. There the app box's identity strip carries
// the app name, the claim and the three axes, because 54 px of page chrome on a
// 135 px panel is a third of the screen spent saying the same thing twice. One
// owner per fact, and on that panel the box is the owner.
typedef enum { HDR_WIDE = 0, HDR_NARROW, HDR_NONE } hdr_variant_t;

static hdr_variant_t header_variant(void)
{
    const int w = (int)lv_display_get_horizontal_resolution(NULL);
    const int h = (int)lv_display_get_vertical_resolution(NULL);
    if (h < 200) return HDR_NONE;
    return w < HB_HEADER_WIDE_MIN ? HDR_NARROW : HDR_WIDE;
}

typedef struct {
    int32_t status, header, actions, activity, content;
    int8_t  activity_lines;
    int8_t  axes_rows;
    bool    axes_folded;
} page_budget_t;

// The budget as applied to the page, after the snap gave the leftover pixels to a
// band. The computed budget is what the page was planned with; this is what it
// was built with, and the report quotes this.
static page_budget_t s_applied;
static bool s_applied_valid;

/* One description of the header, used both to size the band and to build the
 * rows inside it. Two descriptions is how the 240x240 panel got a header 2 px
 * shorter than its own children, and a band that is clipped by its parent is a
 * band nobody sees and no report mentions. */
typedef struct {
    int32_t row1;   // the way back and the name
    int32_t row2;   // the verdict chip, narrow only
    int32_t axes;   // the axes line, as many rows as its words need
    int32_t gap;
    int32_t total;
} header_metrics_t;

static const char *s_axes_full;   // the words
static const char *s_axes_fold;   // the abbreviations, used only when they fit and the words do not
/* Item 45: one decision, one answer. s_axes_chosen is what the band draws, decided in the budget from the same
 * arithmetic that sizes the rows, so the words and the height come from one answer instead of two. The draw path
 * decides nothing; where the measured width or the rows disagree with the budget it corrects the decision ONCE
 * (s_axes_corrected, cleared when the words change), and a disagreement that survives that is a named failure rather
 * than another pass. */
static const char *s_axes_chosen;
static bool s_axes_corrected;
static bool s_axes_correcting;
static bool s_axes_force_fold;

/* The rows the axes line needs at the width the panel actually offers. Measured,
 * not assumed: the same words need one row on a 320 px panel, two on a 240 px
 * one and three on a 170 px one, and a row that was never measured is a row that
 * either wastes height or cuts a fact. */
static int32_t axes_rows_needed(const char *text)
{
    if (!text || !text[0]) return 1;
    // The width the label is given, from the same three numbers the row is built
    // with: its own padding, the gap before the spacer, and the spacer. A width
    // guessed here and a width laid out there is two answers to one question.
    const int32_t avail = (int32_t)lv_display_get_horizontal_resolution(NULL)
                          - 2 * HB_AXES_PAD_H - HB_AXES_GAP - HB_AXES_SPACER_W;
    lv_point_t sz;
    lv_txt_get_size(&sz, text, hb_fonts()->f_xs, 0, 0, avail, LV_TEXT_FLAG_NONE);
    int32_t rows = (sz.y + hb_fonts()->f_xs->line_height - 1) / hb_fonts()->f_xs->line_height;
    if (rows < 1) rows = 1;
    if (rows > 3) rows = 3;
    return rows;
}

static header_metrics_t header_metrics(hdr_variant_t v, int32_t axes_rows)
{
    const lv_font_t *xs = hb_fonts()->f_xs;
    const lv_font_t *sm = hb_fonts()->f_sm;
    const lv_font_t *title = (v == HDR_WIDE) ? hb_fonts()->f_lg : sm;
    header_metrics_t m;
    m.row1 = 0; m.row2 = 0; m.axes = 0; m.total = 0;
    m.gap = HB_HEADER_ROW_GAP;
    if (v == HDR_NONE) return m;
    m.row1 = title->line_height + 2 * HB_HEADER_ROW_PAD_V;
    m.row2 = (v == HDR_NARROW) ? sm->line_height + 2 * HB_CHIP_ROW_PAD_V : 0;
    m.axes = axes_rows * xs->line_height + 2 * HB_AXES_ROW_PAD_V;
    m.total = m.row1 + m.gap + m.axes + (m.row2 ? m.row2 + m.gap : 0);
    return m;
}

/* The activity strip: its top rule, its own padding, the label, the lines, and
 * the gaps between the rows. The gaps are rows too. Leaving them out of the sum
 * is how the last line came to end on the frame's last row: the box was 58 px
 * and its own children needed 66. */
static int32_t activity_height(int32_t lines)
{
    if (lines <= 0) return 0;
    const lv_font_t *xs = hb_fonts()->f_xs;
    return 1 + 2 * HB_ACTIVITY_PAD_V + xs->line_height
           + lines * (xs->line_height + HB_ACTIVITY_ROW_GAP);
}

static bool cur_actions_used(void)
{
    return s_app_actions && lv_obj_get_child_count(s_app_actions) > 0;
}

static page_budget_t page_budget(bool actions_used)
{
    const lv_font_t *xs = hb_fonts()->f_xs;
    const lv_font_t *sm = hb_fonts()->f_sm;
    const int32_t disp_h = (int32_t)lv_display_get_vertical_resolution(NULL);
    const hdr_variant_t v = header_variant();
    const bool narrow = (v == HDR_NARROW);
    const int32_t min_content = HB_CONTENT_MIN_LINES * xs->line_height;

    page_budget_t b;
    b.status   = sm->line_height + 2 * HB_STATUS_PAD_V;
    b.actions  = actions_used ? (sm->line_height + 2 * HB_BUTTON_PAD_V) : 0;
    b.axes_folded = false;
    /* 11v: the rows the axes line gets, decided once. The narrow panel can hold two lines of the full words and
     * spends two on them; every other panel gives the line one, because there the height is the scarce thing. A
     * line that needs more rows than that is folded to its abbreviations, and only then: the fold was also being
     * taken at draw time whenever the full words did not fit a single row, so the 170 px header reserved two rows
     * and drew one line in them - the empty band under the pill was a row nobody filled. */
    const int32_t axes_cap = (v == HDR_NARROW) ? 2 : 1;
    if (v != HDR_NONE) {
        int32_t r = axes_rows_needed(s_axes_full);
        if (r > axes_cap && s_axes_fold && s_axes_fold[0]) {
            const int32_t fr = axes_rows_needed(s_axes_fold);
            if (fr <= axes_cap) { b.axes_folded = true; r = fr; }
        }
        /* Item 45: the width the row will give the label is part of the same decision as the rows. Before this the
         * budget sized the band from the FULL words and the draw path then folded to the short ones because they were
         * laid out narrower than the estimate - a two-row band holding one row of ink, on 36 pages. The estimate is the
         * same three constants axes_rows_needed wraps against, so the words and the height come from one answer. */
        if (!b.axes_folded && s_axes_fold && s_axes_fold[0]) {
            const int32_t avail_w = (int32_t)lv_display_get_horizontal_resolution(NULL)
                                    - 2 * HB_AXES_PAD_H - HB_AXES_GAP - HB_AXES_SPACER_W;
            lv_point_t nat;
            lv_txt_get_size(&nat, s_axes_full, hb_fonts()->f_xs, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            if (avail_w > 0 && nat.x > avail_w) {
                b.axes_folded = true;
                r = axes_rows_needed(s_axes_fold);
            }
        }
        b.axes_rows = r > axes_cap ? axes_cap : r;
        s_axes_chosen = b.axes_folded ? s_axes_fold : s_axes_full;
    } else {
        b.axes_rows = 0;
        s_axes_chosen = s_axes_full;
    }
    b.header   = (v == HDR_NONE) ? 0 : header_metrics(v, b.axes_rows).total;
    b.activity_lines = HB_ACTIVITY_LINES_MAX;
    b.activity = activity_height(b.activity_lines);

    int32_t content = disp_h - b.status - b.header - b.actions - b.activity;
    // The give-up order (D87): the activity strip gives a line at a time, then
    // goes; then the axes line folds to its abbreviations; then the action bar
    // gives its padding and never its buttons. The content region never gives.
    while (content < min_content && b.activity_lines > 0) {
        b.activity_lines--;
        b.activity = activity_height(b.activity_lines);
        content = disp_h - b.status - b.header - b.actions - b.activity;
    }
    if (content < min_content && narrow && !b.axes_folded && s_axes_fold && s_axes_fold[0]) {
        b.axes_folded = true;
        b.axes_rows = axes_rows_needed(s_axes_fold);
        b.header = header_metrics(v, b.axes_rows).total;
        content = disp_h - b.status - b.header - b.actions - b.activity;
    }
    if (content < min_content && b.actions) {
        b.actions = sm->line_height + 4;
        content = disp_h - b.status - b.header - b.actions - b.activity;
    }
    b.content = content;
    return b;
}

static int32_t header_height(void)
{
    const bool actions = s_app_actions && lv_obj_get_child_count(s_app_actions) > 0;
    return page_budget(actions).header;
}


static void fit_workspace(lv_obj_t *w, const page_budget_t *b)
{
    if (!w) return;
    // One source of truth for one number. The budget decides how tall the content
    // region is, and the box is given that height here, before anything measures
    // it. Giving it the height after the fact did not take effect in the same
    // frame: the box still measured the whole page, the edge was found against a
    // region taller than the one the strip below leaves, and the row it kept was
    // the row the strip then cut in half.
    if (b && b->content > 0) {
        lv_obj_set_flex_grow(w, 0);
        lv_obj_set_height(w, (lv_coord_t)b->content);
    }
    lv_obj_update_layout(w);
    const int32_t avail = lv_obj_get_content_height(w);
    const uint32_t n = lv_obj_get_child_count(w);
    if (n == 0 || avail <= 0) return;
    const int32_t gap = (int32_t)lv_obj_get_style_pad_row(w, 0);
    int32_t total = gap * (int32_t)(n - 1);
    for (uint32_t i = 0; i < n; i++) total += lv_obj_get_height(lv_obj_get_child(w, i));
    if (total <= avail) return;

    // A page that overflows by less than one line box does not need a scroll
    // region: it needs its own padding back. Left alone it drew a one-pixel
    // scroll bar, which reads as a speck on the edge rather than "there is more",
    // and a reader is right to read that as damage.
    const lv_coord_t lh = hb_fonts()->f_xs->line_height;
    if (total - avail <= lh) {
        const lv_coord_t pad = lv_obj_get_style_pad_top(w, 0);
        if (pad > 2) {
            lv_obj_set_style_pad_top(w, 2, 0);
            lv_obj_set_style_pad_bottom(w, 2, 0);
            lv_obj_update_layout(w);
            const int32_t avail2 = lv_obj_get_content_height(w);
            int32_t total2 = gap * (int32_t)(n - 1);
            for (uint32_t i = 0; i < n; i++) total2 += lv_obj_get_height(lv_obj_get_child(w, i));
            if (total2 <= avail2) return;
        }
    }

    // The page is taller than the panel. It used to be scaled down to fit, which
    // meant a paragraph given 37 px for four lines had its last line cut by the
    // frame edge: a finished-looking page that had silently dropped a fact. A
    // child is never shrunk below the height its own line boxes need. The
    // workspace scrolls instead, which is honest and reversible; a clipped line
    // is neither.
    lv_obj_set_scroll_dir(w, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(w, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_update_layout(w);
}

/* The largest descendant edge that fits inside `limit`, in the workspace's own
 * content coordinates. Rows live inside panels, so the walk goes through them:
 * stopping at the panel level would call a cut panel "whole". */
static int32_t snap_edge(lv_obj_t *o, int32_t limit, int32_t origin_y)
{
    int32_t best = 0;
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        const int32_t top = a.y1 - origin_y;
        const int32_t bot = a.y2 + 1 - origin_y;
        if (top >= limit) continue;
        // A panel whose own rows run past its box is clipping them, so its bottom
        // edge is a cut, not a boundary: only its rows can end the region. A panel
        // that fits and holds everything is a boundary in itself.
        int32_t kid_bot = 0;
        const uint32_t kn = lv_obj_get_child_count(c);
        for (uint32_t k = 0; k < kn; k++) {
            lv_obj_t *g = lv_obj_get_child(c, k);
            if (lv_obj_has_flag(g, LV_OBJ_FLAG_HIDDEN)) continue;
            lv_area_t ga;
            lv_obj_get_coords(g, &ga);
            if (ga.y2 + 1 > kid_bot) kid_bot = ga.y2 + 1;
        }
        const bool overflows = kn > 0 && kid_bot > a.y2 + 1;
        int32_t edge = 0;
        if (!overflows && bot <= limit) edge = bot;
        // A label that straddles the edge ends on its last whole line. Without
        // this the paragraph moved below the fold entirely and the frame showed
        // nothing of it, which is the other way to lose a sentence.
        if (lv_obj_check_type(c, &lv_label_class)) {
            const lv_font_t *f = lv_obj_get_style_text_font(c, LV_PART_MAIN);
            const int32_t lh = f ? (int32_t)f->line_height : 0;
            if (bot > limit && lh > 0 && limit > top) {
                const int32_t lines = (limit - top) / lh;
                if (lines > 0 && top + lines * lh > edge) edge = top + lines * lh;
            }
        }
        // A row is one thing. A container about a row's height that straddles the
        // edge moves whole rather than being halved, so it ends the region at its
        // own top and the walk does not look inside it. Anything taller than that
        // is a block, and a block ends on a line of its text.
        if (!lv_obj_check_type(c, &lv_label_class) && bot > limit) {
            const lv_font_t *xs = hb_fonts()->f_xs;
            const int32_t row_h = 3 * (xs ? (int32_t)xs->line_height : 0);
            if (row_h > 0 && (a.y2 - a.y1 + 1) <= row_h) {
                if (top > best) best = top;
                continue;
            }
        }
        if (overflows || bot > limit) {
            // Inside a child the boundary is the child's own clip as well as the
            // region's: a panel that ends at 102 clips its rows there, so the
            // deepest whole row inside it is the edge, not the panel's bottom.
            int32_t inner_limit = limit;
            const int32_t child_bot = a.y2 + 1 - origin_y;
            if (child_bot < inner_limit) inner_limit = child_bot;
            const int32_t inner = snap_edge(c, inner_limit, origin_y);
            if (inner > edge) edge = inner;
        }
        if (edge > best) best = edge;
    }
    return best;
}

/* A row is drawn whole or not at all. The visible region ends where the next row
 * begins, not in the middle of its glyphs, and the pixels that are left over go to
 * the band below, so the page is still full and nothing partial is drawn as though
 * it were whole. The scroll bar is what says more follows (D87). */
static int32_t snap_workspace(lv_obj_t *w, const page_budget_t *b)
{
    if (!w) return 0;
    lv_obj_update_layout(w);
    const int32_t content = lv_obj_get_content_height(w);
    if (content <= 0) return 0;
    lv_area_t wa;
    lv_obj_get_coords(w, &wa);
    const int32_t pad_t = (int32_t)lv_obj_get_style_pad_top(w, 0);
    const int32_t edge = snap_edge(w, content, wa.y1 + pad_t);
    if (edge <= 0 || edge >= content) {
        // The box itself is not cut, but a panel inside it may be clipping its own
        // rows, and that shows a half line just as plainly.
        snap_clipped(w);
        return 0;
    }
    const int32_t leftover = content - edge;
    lv_obj_set_flex_grow(w, 0);
    // edge is exclusive, so this height ends the box on the last whole row or the
    // last whole line. The bottom padding is not added back: it would show the top
    // of the next line, which is the thing this exists to prevent.
    lv_obj_set_height(w, (lv_coord_t)(edge + pad_t));
    // With a strip below, the pixels it gave up go back to it so the page is still
    // full. Without one they stay as margin, and the bar says more follows.
    if (s_app_activity && b->activity > 0)
        lv_obj_set_height(s_app_activity, (lv_coord_t)(b->activity + leftover));
    lv_obj_update_layout(w);
    fit_boxes(w);
    lv_obj_update_layout(w);
    snap_clipped(w);
    return leftover;
}

// One place builds the axes line, so the launch-refused path cannot leave the
// previous app's claim on screen and the two paths cannot drift apart. Two forms
// are built here - the words and their abbreviations - and the budget decides
// which one is drawn, by measuring whether the words fit the rows the panel can
// afford. The abbreviations are a give-up, not a style.
static char s_axes_full_buf[192];
static char s_axes_fold_buf[96];
static const char *s_axes_want = "";

/* The words the band was set to, before the toolkit had a chance to shorten them.
 * The frame checker compares the drawn line against this: a band that says
 * "OBSERVED NONE  CONFIRM..." has lost the verdict it exists to carry, and only
 * the string that was asked for can tell a shortened band from a short one. */
const char *hb_ui_app_axes_want(void) { return s_axes_want; }


static void header_apply(const page_budget_t *b);   /* item 45: the correction re-derives the band's heights */

static void axes_draw(int32_t rows)
{
    if (!s_app_axes) return;
    /* The words follow from the room the line has: the full ones when they fit, the abbreviations when they do not.
     * This used to be a second decision, taken here, that asked whether the full words fitted on ONE row - so a
     * header sized for two rows drew one and left the second empty.
     *
     * The width the label is actually given, not the width the header's arithmetic expected. On the 240 px panel the
     * row carries more than the label, and the estimate came out 31 px wider than the box the label got, so the full
     * words were judged to fit, drawn, and shortened with a dot - a status band that ends "CONFIR..." on the board
     * where the band is the only place the verdict appears (E4, five frames). Measured after a layout pass, and the
     * abbreviations are chosen when the words do not fit the box that exists. */
    lv_obj_update_layout(s_app);
    /* The box the label was actually laid out in. lv_obj_get_width answers the width that was asked for - 216 px -
     * and the flex row gives it 185, so the request is not the fact to measure against. The laid-out coords are,
     * and they are zero only before the first layout, where the requested width is all there is. */
    lv_area_t laid;
    lv_obj_get_coords(s_app_axes, &laid);
    const int32_t drawn_w = (laid.x2 > laid.x1) ? (int32_t)(laid.x2 - laid.x1 + 1) : 0;
    const int32_t asked = (int32_t)lv_obj_get_width(s_app_axes);
    const int32_t have = (drawn_w > 0 && drawn_w < asked) ? drawn_w : asked;
    /* Item 45: the decision was taken in the budget and this path draws it. What is left here is what the budget cannot
     * know - the width the label was laid out in and the rows it actually got - and it is used once, to correct the
     * decision. Three facts decide it, all measured here:
     *   rows == 0     the give-up order took the line away on this panel, and the label is drawn in the row it built
     *                 anyway: the short words are the only honest answer, and the full ones come back dotted (E4).
     *   need > rows   the words do not fit the rows they were given: fold, and the band follows the fold.
     *   need < rows   the words need fewer rows than the band reserved: the band is taller than its ink, which is this
     *                 item, so the band gives the difference back to the content region. */
    const int32_t lh = hb_fonts()->f_xs->line_height;
    const char *want = s_axes_chosen ? s_axes_chosen : s_axes_full_buf;
    lv_point_t nat;
    lv_txt_get_size(&nat, want, hb_fonts()->f_xs, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int32_t need = rows;
    if (have > 0) {
        lv_point_t sz;
        lv_txt_get_size(&sz, want, hb_fonts()->f_xs, 0, 0, have, LV_TEXT_FLAG_NONE);
        need = (sz.y + lh - 1) / lh;
        if (need < 1) need = 1;
    }
    if (rows <= 0 && s_axes_fold_buf[0] && want != s_axes_fold_buf) {
        want = s_axes_fold_buf;   /* no rows for the line: the short words, and no dot */
        need = 1;
    } else if (need > rows && !s_axes_force_fold && s_axes_fold_buf[0] && want != s_axes_fold_buf) {
        s_axes_force_fold = true;
        s_axes_corrected = true;
        s_axes_correcting = true;
        const page_budget_t nb = page_budget(cur_actions_used());
        header_apply(&nb);
        if (s_app_workspace && nb.content > 0) lv_obj_set_height(s_app_workspace, (lv_coord_t)nb.content);
        s_axes_correcting = false;
        want = s_axes_chosen ? s_axes_chosen : s_axes_fold_buf;
    } else if (need < rows && !s_axes_correcting && rows > 0) {
        const lv_coord_t give = (lv_coord_t)((rows - need) * lh);
        if (s_app_axes) lv_obj_set_height(s_app_axes, (lv_coord_t)(need * lh));
        if (s_hdr_axrow) lv_obj_set_height(s_hdr_axrow, (lv_coord_t)(need * lh));
        if (s_app_header) lv_obj_set_height(s_app_header, (lv_coord_t)(lv_obj_get_height(s_app_header) - give));
        if (s_app_workspace) lv_obj_set_height(s_app_workspace, (lv_coord_t)(lv_obj_get_height(s_app_workspace) + give));
        lv_obj_update_layout(s_app);
    } else if (need > rows && s_axes_force_fold && !s_axes_correcting) {
        hb_log_write(HB_LOG_WARN, "axes", "the band's words do not fit the row after one correction: %d row(s) "
                     "needed, %d given, %d px wide", (int)need, (int)rows, (int)have);
    }
    const char *t = want;
    s_axes_want = t;
    if (strcmp(lv_label_get_text(s_app_axes), t) == 0) return;
    lv_label_set_text(s_app_axes, t);
    // The label takes its width from the flex row, so it has to be laid out again
    // after the text changes: a 0-wide label draws its whole string and runs off
    // the panel, which is what the launch-refused path did.
    lv_obj_update_layout(s_app);
}

/* Q395: a refusal with no sentence draws no fact row at all. "DID NOT START" was still a readout where the
 * application has no facts to read out, and on a narrow panel the spelled-out axes form read as data too
 * ("OBS NONE / CF NONE"). The page already hides the activity strip for a page that never started; the body
 * sentence carries the whole message, so the row goes with the strip. */
static void set_axes_none(void)
{
    if (!s_app_axes) return;
    s_axes_full_buf[0] = 0;
    s_axes_fold_buf[0] = 0;
    s_axes_full = s_axes_full_buf;
    s_axes_fold = s_axes_fold_buf;
    lv_label_set_text(s_app_axes, "");
    lv_obj_add_flag(s_app_axes, LV_OBJ_FLAG_HIDDEN);
    if (s_hdr_axrow) {
        lv_obj_add_flag(s_hdr_axrow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(s_hdr_axrow, 0);
    }
    lv_obj_update_layout(s_app);
}

/* Q391 closed: the refusal page's fact row. hb_app_refusal() is the sentence the start hook built and the manager kept -
 * "the radio, held by wifi-lab" - and nothing read it, so the page said REFUSED and the reason was dropped one
 * call after it was written. The axes line is the one line a refusal page has for a fact, so the sentence goes
 * there; the axes facts stay as the fallback for a refusal that carries no sentence. */
static void set_axes_text(const char *s)
{
    if (!s_app_axes) return;
    snprintf(s_axes_full_buf, sizeof s_axes_full_buf, "%s", s);
    snprintf(s_axes_fold_buf, sizeof s_axes_fold_buf, "%s", s);
    s_axes_full = s_axes_full_buf;
    s_axes_fold = s_axes_fold_buf;
    axes_draw(page_budget(cur_actions_used()).axes_rows);
}

/* Q789: the sentence a refusal draws. One place, so a checker reads the words the page would draw instead of a copy of
 * them, and a page that changes its sentence cannot leave a checker asserting the old one. */
static hb_result_t s_refusal_code;

hb_result_t hb_ui_refusal_code(void) { return s_refusal_code; }

const char *hb_ui_refusal_sentence(hb_result_t r)
{
    return r == HB_ERR_REGISTER ? "The register refuses this class of application. No permission changes that."
            : r == HB_ERR_IMAGE
            ? "This device's manifest disowns the running image. Flash the signed build, then start it again."
            : r == HB_ERR_IMAGE_UNVERIFIED
            ? "The device could not verify its own image, so it will not run this. Check the manifest."
            : r == HB_ERR_TOKEN
            ? "The scope token in force does not cover this application. Install one that does."
            : r == HB_ERR_PAYLOAD
            ? "The device could not build this application's record. Nothing is wrong with the card or the permissions."
            : r == HB_ERR_SCOPE
            ? "This application only runs inside a scope a signed token authorises. Install one in Mission Center."
            : r == HB_ERR_UNRECORDED
            ? "The device could not write the authorisation record. Check the card, then start it again."
            : r == HB_ERR_PERM
            ? "Grant the permissions it declares in Settings, then start it again."
            : r == HB_ERR_STATE
            ? "Arm it first: this application asks for a confirmation before it runs."
            /* Q391 closed: the sentence names the resource and who holds it when the hook gave one. When it did not,
             * the line above is the axes facts, and a body sentence pointing at them would be pointing at
             * nothing - so the fallback sentence stands on its own. */
            : r == HB_ERR_RESOURCE
            ? (hb_app_refusal()[0]
               /* UI-COPY-01: this read "The line above names what it could not get, and who has it" - a sentence about
                * the page, addressed to nobody, printed at the moment a person has just been told no. The line above
                * already names the resource and the application holding it; the body's job is the thing to do. */
               ? "Close that application, then start this again."
               : "The device could not give it what it needs to start. Wait for the application holding it, then start it again.")
            : "It cannot start on this board.";
}

static void set_axes_line(const hb_claim_t *cl)
{
    if (!s_app_axes) return;
    s_axes_corrected = false;
    s_axes_force_fold = false;
    if (!cl) {
        snprintf(s_axes_full_buf, sizeof s_axes_full_buf, "NO CAPABILITY CLAIM");
        snprintf(s_axes_fold_buf, sizeof s_axes_fold_buf, "NO CLAIM");
    } else if (cl->test_id && cl->hardware) {
        snprintf(s_axes_full_buf, sizeof s_axes_full_buf,
                 "OBSERVED %s (%s) / CONFIRM %s",
                 hb_evidence_name(cl->evidence), cl->test_id, hb_confirm_name(cl->confirm));
        snprintf(s_axes_fold_buf, sizeof s_axes_fold_buf,
                 "OBS %s (%s) / CF %s",
                 hb_evidence_name(cl->evidence), cl->test_id, hb_confirm_name(cl->confirm));
    } else if (cl->evidence == HB_EVID_NONE && cl->confirm == HB_RB_NONE) {
        /* UI-COPY-01 item 2: with nothing observed and nothing confirmed the band read "OBSERVED NONE /
         * CONFIRM NONE", and on the 240 px panel it folded to "OBS NONE / CF NONE" - a person reading that sees a
         * form that was never filled in, not a verdict. "NONE" is the name of a value here, and a value's name is
         * not what a screen says to the person holding it. The two facts stay two facts: nothing has been observed
         * and nothing is confirmed. */
        snprintf(s_axes_full_buf, sizeof s_axes_full_buf, "NOTHING SEEN / NOT CONFIRMED");
        /* The fold has to fit the band that folds it: "NOTHING SEEN / NOT CONFIRMED" is 27 characters and the
         * narrow band shortened it with a dot, which is E4's defect - a band that ends "NOT CONFI..." says less
         * than the two words it kept. Nothing seen cannot have been read back, so the folded form carries the
         * whole verdict it can carry and no ellipsis. Both forms open with the same two words, so a person who moves
         * from one board to another reads one sentence at two widths rather than two different states. */
        snprintf(s_axes_fold_buf, sizeof s_axes_fold_buf, "NOTHING SEEN");
    } else {
        /* Two facts and a separator: "OBSERVED NONE  CONFIRM NONE  BUILT" read as one sentence and was cut
         * before it said anything. The build decision is not a per-case count - the verdict chip above the
         * line carries it - and two counters with a separator cannot be read as a phrase. */
        /* Q770: the branch above stopped saying "NONE" to a person and this one did not - the 240 px panel showed
         * "OBSERVED NONE / CONFIRM NONE" on two frames, which is the form that was never filled in rather than the
         * verdict. The names stay the register's words; the screen says what the person is looking at. */
        const char *ev = hb_evidence_name(cl->evidence);
        const char *cf = hb_confirm_name(cl->confirm);
        const char *ev_say = strcmp(ev, "NONE") ? ev : "NOTHING";
        const char *cf_say = strcmp(cf, "NONE") ? cf : "NOT CONFIRMED";
        snprintf(s_axes_full_buf, sizeof s_axes_full_buf,
                 "OBSERVED %s / CONFIRM %s", ev_say, cf_say);
        snprintf(s_axes_fold_buf, sizeof s_axes_fold_buf, "OBS %s / CF %s", ev_say, cf_say);
    }
    s_axes_full = s_axes_full_buf;
    s_axes_fold = s_axes_fold_buf;
    axes_draw(page_budget(cur_actions_used()).axes_rows);
}

// The header is one band and four rows; both are sized here from the same
// metrics the budget used, so the children always add up to the band.
static void header_apply(const page_budget_t *b)
{
    const hdr_variant_t v = header_variant();
    const header_metrics_t m = header_metrics(v, b->axes_rows);
    if (s_app_header) lv_obj_set_height(s_app_header, (lv_coord_t)m.total);
    if (s_hdr_row1) lv_obj_set_height(s_hdr_row1, (lv_coord_t)m.row1);
    if (s_hdr_row2) lv_obj_set_height(s_hdr_row2, (lv_coord_t)(v == HDR_NARROW ? m.row2 : m.axes));
    if (s_hdr_axrow && s_hdr_axrow != s_hdr_row2)
        lv_obj_set_height(s_hdr_axrow, (lv_coord_t)m.axes);
    if (s_app_axes && b->axes_rows)
        lv_obj_set_height(s_app_axes, (lv_coord_t)(b->axes_rows * hb_fonts()->f_xs->line_height));
    axes_draw(b->axes_rows);
}

// Every band on the page takes its height from one budget, on both the page that
// opens and the page that is refused. The refusal path used to leave the header
// at whatever the last app left it, so a three-row axes line was drawn into a
// one-row box.
static void apply_budget(const page_budget_t *b)
{
    header_apply(b);
    if (s_app_actions) {
        lv_obj_set_height(s_app_actions, (lv_coord_t)b->actions);
        if (b->actions) lv_obj_clear_flag(s_app_actions, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_app_actions, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_app_activity) {
        if (b->activity) {
            lv_obj_clear_flag(s_app_activity, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_height(s_app_activity, (lv_coord_t)b->activity);
        } else {
            lv_obj_add_flag(s_app_activity, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_height(s_app_activity, 0);
        }
    }
    s_activity_lines = b->activity_lines;
}

/* Does the app's column need more room than the region gives it? Measured from
 * the column itself, so the answer is about this page and not about a constant. */
static bool column_overflows(lv_obj_t *w, int32_t content)
{
    if (!w || content <= 0) return false;
    const int32_t pad_t = (int32_t)lv_obj_get_style_pad_top(w, 0);
    const int32_t pad_b = (int32_t)lv_obj_get_style_pad_bottom(w, 0);
    const int32_t avail = content - pad_t - pad_b;
    const uint32_t n = lv_obj_get_child_count(w);
    if (!n) return false;
    const int32_t gap = (int32_t)lv_obj_get_style_pad_row(w, 0);
    int32_t total = gap * (int32_t)(n - 1);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(w, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        total += (int32_t)lv_obj_get_height(c);
    }
    return total > avail;
}

/* The workspace's own padding, which a view's panel cannot draw in. A body
 * measured against the box while it is drawn inside the padding is a body that
 * much taller than the room it has: that is the 12 px a row of app-subghz lost
 * on a 240 px panel (sweep app-subghz, t-deck and t-embed-cc1101). */
static int32_t ws_pad(void)
{
    if (s_app_workspace) {
        return (int32_t)lv_obj_get_style_pad_top(s_app_workspace, 0)
               + (int32_t)lv_obj_get_style_pad_bottom(s_app_workspace, 0);
    }
    const bool shortp = (header_variant() == HDR_NONE);
    const int32_t dh = (int32_t)lv_display_get_vertical_resolution(NULL);
    const bool tight = shortp || dh <= 240;
    return 2 * (shortp ? 4 : (tight ? 6 : 8));
}

int hb_ui_app_region_max(void)
{
    /* The content region if the activity strip gave all its lines back, less the
     * workspace padding the panel cannot use. The strip is the first thing the
     * page gives up (D87), so this is the largest region a view can ask for, and
     * asking for it is what makes the strip yield instead of the app being
     * squeezed into a single row. */
    const page_budget_t b = page_budget(cur_actions_used());
    const int32_t inner = b.content + b.activity - ws_pad();
    return inner > 0 ? (int)inner : 0;
}

int hb_ui_app_region(void)
{
    // The content region the app page will get, from the one place that decides
    // it, less the padding the panel cannot use. A view that needs a number asks
    // here instead of guessing one for a board.
    const int32_t inner = page_budget(cur_actions_used()).content - ws_pad();
    return inner > 0 ? (int)inner : 0;
}

void hb_ui_open_app(const char *id)
{
    const hb_app_t *app = hb_app_find(id);
    if (!app) { HB_LOGW("ui", "unknown app %s", id ? id : "?"); return; }

    /* One page, one note: reset before anything is built. The surface that draws it binds itself during the
     * view - the app box, in the slot the state word uses on a panel with no header band. */
    /* Q706: the page being left is removed before the new one is built. */
    hosted_end();
    hb_app_fit_reset();
    hb_status_bar_note("");

    hb_result_t r = hb_app_launch(id);
#ifdef HB_HOST_BUILD
    /* Harness fixture, and it is labelled as one: draw the refusal page for an injected
     * result, so each sentence can be rendered without the device state that would produce it.
     * A frame from this proves the sentence fits the card; it says nothing about whether an
     * operator can reach that state, and reachability stays a code question. */
    if (getenv("HB_FORCE_REFUSAL"))
        r = (hb_result_t)strtol(getenv("HB_FORCE_REFUSAL"), NULL, 10);
    /* Q391 closed: the sentence a hook builds is a fixture too, because a frame of the refusal page has to show the line
     * this row is about. Same limit as the code above: the frame proves the sentence fits, not that an operator
     * can reach the state that produces it. */
    if (getenv("HB_FORCE_REFUSAL_WHAT"))
        (void)hb_app_refuse(getenv("HB_FORCE_REFUSAL_WHAT"));
#endif
    if (r == HB_ERR_STATE) {
        /* It is already running and its page is what should be on screen, so there
         * is nothing to build. Rebuilding it here was the second half of Q61 closed. */
        page_show(s_app);
        return;
    }
    if (r != HB_OK) {
        lv_label_set_text_fmt(s_app_title, "%s", app->name);
        // One word, on every panel. "PERMISSION REQUIRED" is a 164 px chip that
        // overflowed a 170 px header and a 320 px one alike; the line underneath
        // already says which permission and why, so the chip only has to say the
        // launch was refused.
        hb_chip_set_text(s_app_chip, "REFUSED");
        s_app_chip_col = HB_C_WARN;
        /* Q830: the code this page is explaining, kept where the frame record can read it. The page's sentence is
         * chosen from this code and nothing else, and a record that carries the code is a record a check can hold the
         * sentence to. */
        s_refusal_code = r;
        lv_obj_set_style_bg_color(s_app_chip, hb_hex(s_app_chip_col), 0);
        lv_obj_clear_flag(s_app_chip, LV_OBJ_FLAG_HIDDEN);
        {
            /* UI-COPY-01: the fact row carried the gate's own decision name - "refused: this device could not check
             * the image it booted" - while the body sentence came from the result. Two sources for one reason, so the
             * two could disagree, and the gate's wording is written for a log. The page prints one reason, from the
             * result, in the body below; the row says the one thing the page knows for certain. */
            const char *sentence = hb_app_refusal();
            (void)sentence;
            /* Q375 closed's frame check caught this: with no sentence the line showed the axes facts, and
             * "OBSERVED NONE / CONFIRM NONE" is a claim about what an application saw - on a page for an
             * application that never ran. It is Q352's shape: the absence of a run presented as its result. A
             * refusal page says the one true thing it knows, which is that the application did not start; the
             * axes belong on a page that ran. */
            set_axes_none();
        }
        lv_obj_clean(s_app_workspace);
        lv_obj_clean(s_app_activity);
        // The page has to be on screen and laid out before a paragraph inside it
        // can be measured. Measured first, the workspace reported a height of one
        // pixel on the short-panel board and the refusal drew nothing at all.
        page_show(s_app);
        {
            const page_budget_t rb = page_budget(false);
            apply_budget(&rb);
        }
        // A page that never started has no activity to report, and an empty strip
        // is a band of dead space under the one sentence the page exists to show.
        if (s_app_activity) {
            lv_obj_add_flag(s_app_activity, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_height(s_app_activity, 0);
            s_activity_lines = 0;
        }
        {
            page_budget_t rb = page_budget(false);
            rb.activity = 0;
            rb.content = (int32_t)lv_obj_get_height(s_app_workspace);
            s_applied = rb;
            s_applied_valid = true;
        }
        lv_obj_update_layout(s_app);
        // Each refusal says the thing that actually refused it. The old pair told
        // an operator to grant permissions when the app was simply not armed,
        // which sends them to the wrong screen and leaves the real cause unstated.
        /* Q789: the sentence a refusal draws, in one function, so the harness's expectation for each refusal frame is
         * read from here instead of carrying six copies of these words. */
        const char *why = hb_ui_refusal_sentence(r);
        /* UI-COPY-01: for a resource refusal the page can name the thing, because the start hook named it through
         * hb_app_refuse(). "Close that application" pointed at something the person could not see; this says what is
         * in the way, in the page's own words, and keeps the hook's sentence off the glass. */
        char whybuf[160];
        if (r == HB_ERR_RESOURCE && hb_app_refusal()[0] && strncmp(hb_app_refusal(), "refused:", 8) != 0) {
            const char *what = hb_app_refusal();
            snprintf(whybuf, sizeof whybuf, "%c%s is in use. Close that application, then start this again.",
                     (char)toupper((unsigned char)what[0]), what + 1);
            why = whybuf;
        }

        // hb_app_note measures its own wrapped height from the line box. As a raw
        // label this sentence resolved to zero height on a short board and the
        // page showed REFUSED with nothing under it.
        // A card, not a bare paragraph in the workspace: the card sizes itself to
        // its content, so the sentence is measurable and visible whatever height
        // the empty page's workspace happens to have resolved to at this point.
        lv_obj_t *card = hb_card(s_app_workspace, lv_pct(100), LV_SIZE_CONTENT, false);
        /* UI-COPY-01: the one reason a refused page has to give was set in the smallest face the tree has, in a
         * strip at the top of an otherwise empty page. It is the headline of this page and it is set as one. */
        lv_obj_t *why_note = hb_app_note_face(card, why, HB_C_TXT2, hb_fonts()->f_sm);
        /* UI-COPY-01: what it did not do. A refusal page said what happened and stopped, leaving two thirds of the
         * page empty and the person to work out whether anything had been started, granted or written. Nothing was:
         * the page exists because the application never ran. One dim line under the reason says so, in the words a
         * person would use, and it is true of every refusal on this page because the only way to reach it is a start
         * that returned before the application had a page. */
        lv_obj_t *did_note = hb_app_note_face(card, "Nothing was started, and nothing was changed.",
                                              HB_C_DISABLED, hb_fonts()->f_xs);
        /* A note measures itself and sits at the card's origin, so a second one lands on top of the first. It is
         * placed under it by the first one's own height, not by a number typed here. */
        lv_obj_align_to(did_note, why_note, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 4);
        const page_budget_t rb = page_budget(cur_actions_used());
        apply_budget(&rb);
        fit_workspace(s_app_workspace, &rb);
        snap_workspace(s_app_workspace, &rb);
        /* A scroll bar for four pixels of overflow says "there is more" when there is
         * nothing more: the card's own bottom padding is the whole scroll range, and the
         * refused screen drew a bar beside its single sentence with an empty third of the
         * screen below it. Below a few pixels the page is not scrollable in any sense a
         * person means, so the bar goes. */
        if (lv_obj_get_scroll_bottom(s_app_workspace) <= 6)
            lv_obj_set_scrollbar_mode(s_app_workspace, LV_SCROLLBAR_MODE_OFF);
        return;
    }

    snprintf(s_cur_app, sizeof(s_cur_app), "%s", id);
    hb_app_set_foreground(id);
    /* A title override belongs to the screen that set it, so opening an app clears it before the view runs: a page
     * that wants one sets it again in its own view, and no app inherits another's. */
    s_app_title_override = NULL;
    lv_label_set_text(s_app_title, app->name);
    // The chip carries the capability state, not the category. A reader takes a
    // badge for a verdict, and "LAB" beside a screen the register calls PROVEN is
    // two vocabularies in one place. An app with no claim says so rather than
    // showing a category that can be misread as a status.
    {
        const char *cid = hb_claim_for_app(app->id);
        const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : NULL;
        const hb_cap_state_t st = hb_claim_state(cl);
        lv_obj_clear_flag(s_app_chip, LV_OBJ_FLAG_HIDDEN);
        if (cl) {
            // One derived word on the chip. It cannot read PROVEN unless the
            // register holds hardware evidence that was read back.
            // The full word, always. It used to shorten to the register's short
            // form on a narrow panel, and read at native size "UNPROV" is not a
            // shorter verdict, it is a truncated one. The chip has its own row on
            // a narrow panel and the box measures its own budget on a short one,
            // so the word fits both without being cut.
            hb_chip_set_text(s_app_chip, hb_cap_state_name(st));
            s_app_chip_col = st == HB_CAP_PROVEN ? HB_C_OK
                             : st == HB_CAP_REFUSED ? HB_C_DANGER : HB_C_WARN;
            lv_obj_set_style_bg_color(s_app_chip, hb_hex(s_app_chip_col), 0);
        } else {
            hb_chip_set_text(s_app_chip, "NO CLAIM");
            s_app_chip_col = HB_C_TXT2;
            lv_obj_set_style_bg_color(s_app_chip, hb_hex(s_app_chip_col), 0);
        }
        set_axes_line(cl);
    }
    lv_obj_clean(s_app_workspace);
    lv_obj_clean(s_app_activity);
    /* The page has to be on screen and laid out before a view measures anything.
     * The refusal path below has said so for a while; the normal path did not, so
     * every view that asked for a width at build time was answered by a workspace
     * with no size, and a button bar that wraps measured itself as one row. */
    page_show(s_app);
    lv_obj_update_layout(s_app);
    hb_app_page_bar_forget();     /* the bar of the page that is leaving is not this page's */
    lv_obj_t *vpage = app->view ? app->view(s_app_workspace) : NULL;
    /* Q706: a view that puts its page on the active screen instead of in the workspace it was handed has no owner. The
     * shell hosts that page, so leaving the application deletes it and its rows leave the ring with it. This is the
     * net under the pages that draw themselves; a page that calls hb_ui_page_begin() is already hosted. */
    if (vpage && lv_obj_get_parent(vpage) == lv_screen_active()) hb_ui_page_register(vpage);
    lv_obj_update_layout(s_app_workspace);
    fit_boxes(s_app_workspace);

    // Fit the page from the panel height down, from the budget and not from a set
    // of numbers measured once on one board.
    const bool actions_used = lv_obj_get_child_count(s_app_actions) > 0;
    page_budget_t b = page_budget(actions_used);
    // The activity strip gives up its lines before the app loses a row (D87's
    // order, applied to the need the column actually has rather than to a
    // constant): a 240x240 board spends 66 px on the strip and 89 on the app,
    // and the strip is the part that can go.
    const int32_t disp_h = (int32_t)lv_display_get_vertical_resolution(NULL);
    for (int guard = 0; guard <= HB_ACTIVITY_LINES_MAX; guard++) {
        apply_budget(&b);
        lv_obj_update_layout(s_app);
        if (!column_overflows(s_app_workspace, b.content)) break;
        if (b.activity_lines <= 0) break;
        b.activity_lines--;
        b.activity = activity_height(b.activity_lines);
        b.content = disp_h - b.status - b.header - b.actions - b.activity;
    }
    fit_workspace(s_app_workspace, &b);
    const int32_t leftover = snap_workspace(s_app_workspace, &b);
    lv_obj_update_layout(s_app);
    s_applied = b;
    s_applied.content = b.content - leftover;
    s_applied.activity = b.activity + leftover;
    s_applied_valid = true;
    hb_ui_activity_refresh();
    /* Q262: drawn last, when the header row has a width to measure the chip against. A note set during the
     * build was measured against a row that had not been laid out yet, and a chip measured against nothing
     * is a chip that hides. Q286 closed: the witness is a real page, not the fixture - on cardputer fifteen of the
     * forty-four frames are 22 px short of the record's three rows, and this draws "BODY 22PX" for each. */
    hb_status_bar_note(hb_app_fit_note());
    page_show(s_app);
    /* Q524 closed's other half. Leaving by Home dropped the page's rows out of the group; entering an app kept the
     * launcher's tiles in it, so the ring walked twelve objects nobody could see before it reached the page's first
     * one, and a page turn - which the shell hands up only when the ring is on the group's edge - could never happen
     * on any app page. The driven line read it exactly: three presses on the Sub-GHz page, seq=f,f,f over the
     * launcher's tiles, turned=0, with the page's own anchor still unvisited. The page that is up owns the ring. */
    group_drop_hidden();
    /* Q614: the body is what a press scrolls, and everything above this line can move the focus after the body's own fit
     * asked for it - the header's back control, the box fitter, the give-back loop's relayout. This is the last moment
     * anything on the page moves, so the body's claim is the one that stands. */
    hb_app_body_claim_focus();
}

int hb_ui_status_height(void)
{
    const bool actions = s_app_actions && lv_obj_get_child_count(s_app_actions) > 0;
    return page_budget(actions).status;
}


void hb_ui_budget(int *status, int *header, int *actions, int *activity, int *content)
{
    /* A budget read before it is applied is a budget that does not exist yet. This used to answer with
     * page_budget() instead, silently - and during an app's own build that call can read a display that is
     * not there yet, which is where an activity of -505984416 came from. An app sizes its view from the
     * planned budget (hb_ui_app_region_max(), which recomputes it); the applied budget only exists after the
     * give-back loop has run. Saying so out loud is the difference between a number that is wrong and a
     * number that is known to be absent. */
    /* Q283: the applied budget only exists after a page has run the give-back loop, and three kinds of frame
     * never do - the boot scenes, the shell, and the recovery page, which is a page but not an app. All three
     * were answered with zeros, and the record contradicted itself in the same frame: status_h 32 beside
     * budget.status 0. They get page_budget(), which is what the neighbours of this call already use.
     *
     * The loud line that said "read before applied" is gone with them: with this fallback there is no reader
     * in the tree that can be in that state, and a guard that can only fire on a legitimate state teaches
     * people to ignore it. The state it was written for is still caught, by the frame record: a budget that
     * disagrees with hb_ui_status_height() in the same frame fails check_layout's T5. */
    const page_budget_t b = s_applied_valid ? s_applied : page_budget(cur_actions_used());
    if (status) *status = (int)b.status;
    if (header) *header = (int)b.header;
    if (actions) *actions = (int)b.actions;
    if (activity) *activity = (int)b.activity;
    if (content) *content = (int)b.content;
}

int hb_ui_workspace_height(void)
{
    const bool actions = s_app_actions && lv_obj_get_child_count(s_app_actions) > 0;
    const page_budget_t b = page_budget(actions);
    const lv_coord_t pad = (header_variant() == HDR_NONE) ? 4 : 6;
    const int32_t h = b.content - 2 * (int32_t)pad;
    return h > 0 ? (int)h : 0;
}


bool hb_ui_header_in_box(void) { return header_variant() == HDR_NONE; }

int hb_ui_activity_height(void)
{
    if (!s_app_activity) return 0;
    if (lv_obj_has_flag(s_app_activity, LV_OBJ_FLAG_HIDDEN)) return 0;
    return (int)lv_obj_get_height(s_app_activity);
}

/* The top bar's app name is the shell's, and a screen may replace it with its own string. The field is opt-in and
 * unset by default, so every app that never calls this keeps its name and no view has to know the shell has a field:
 * one function here, not a title argument in twelve views. A multi-page screen is the case that needs it - on a
 * compact panel the page's own title line is dropped (hb_app_panel), and the counter that says which page you are on
 * would otherwise have nowhere to live on that board. */
void hb_ui_set_app_title(const char *s)
{
    s_app_title_override = (s && s[0]) ? s : NULL;
    if (!s_app_title) return;
    if (s_app_title_override) {
        lv_label_set_text(s_app_title, s_app_title_override);
    } else {
        const hb_app_t *a = s_cur_app[0] ? hb_app_find(s_cur_app) : NULL;
        lv_label_set_text(s_app_title, a ? a->name : "");
    }
}

/* Q262: what did not fit, drawn beside the claim chip - the one place a page already says what it is and how
 * far it can be trusted. It is measured before it is shown: a 170 px row is full with the claim and the axes,
 * and a chip that does not fit is a fact that leaves the screen silently, which is the defect this state
 * exists to end. The short form is tried second, and a note that fits in neither is not drawn - the frame
 * record still carries it, and the panel that has the room is named in the commit. */
void hb_ui_activity_refresh(void)
{
    if (!s_app_activity) return;
    lv_obj_clean(s_app_activity);
    const lv_font_t *f = hb_fonts()->f_xs;
    const int32_t max_w = (int32_t)lv_display_get_horizontal_resolution(NULL)
                          - 2 * HB_ACTIVITY_PAD_V - 2;
    hb_label(s_app_activity, "ACTIVITY", HB_C_TXT2, f);
    for (int i = 0; i < s_activity_lines; i++) {
        hb_log_entry_t e;
        if (!hb_log_get((size_t)i, &e)) break;
        char raw[160], line[192];
        snprintf(raw, sizeof raw, "%.10s  %.60s", e.tag, e.msg);
        hb_fit_line(line, sizeof line, raw, max_w, f);
        lv_obj_t *l = hb_label(s_app_activity, line,
                               e.lvl == HB_LOG_ERROR ? HB_C_DANGER
                               : e.lvl == HB_LOG_WARN ? HB_C_WARN : HB_C_TXT2,
                               f);
        lv_obj_set_width(l, lv_pct(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    }
}

/* Q477: the event bus had no subscriber anywhere in the product. Eight publishes over four types
 * went into the queue, the dispatch task found nobody to hand them to, and Settings drew "Events
 * dropped N of M" as a health figure - a number the panel could never be made to show failing,
 * because nothing was ever delivered. A count nothing in the tree can move is decoration.
 *
 * These four types now have a consumer: the callback marks what went stale and the tick rebuilds the
 * page that shows it. The callback runs on the dispatch task, so it sets a flag and touches no LVGL
 * object; a redraw from another task is a defect of its own. The dropped count stays on the panel
 * because it can now move: with a subscriber present the queue can overflow when the dispatch task
 * falls behind, and that is a real loss worth showing. */
static volatile uint32_t s_ev_stale;

static void on_event(const hb_event_t *ev, void *ctx)
{
    (void)ctx;
    if (ev) s_ev_stale |= (1u << (unsigned)ev->type);
}

static void events_subscribe(void)
{
    hb_event_subscribe(HB_EV_SCOPE_CHANGED, on_event, NULL);
    hb_event_subscribe(HB_EV_PERM_CHANGED, on_event, NULL);
    hb_event_subscribe(HB_EV_PERM_DENIED, on_event, NULL);
    hb_event_subscribe(HB_EV_APP_CRASHED, on_event, NULL);
}

static void tick_cb(lv_timer_t *t)
{
    (void)t;
    hb_sys_tick();
    hb_status_bar_refresh(s_bar);
    hb_app_tick(200);
    if (s_cur_app[0]) hb_ui_activity_refresh();
    /* Q834: the notice goes on its own after a few seconds, and the page is rebuilt so the strip disappears with it. */
    if (s_cur_page == s_settings) hb_settings_notice_tick();
    if (s_ev_stale) {
        const uint32_t bits = s_ev_stale;
        s_ev_stale = 0;
        /* Only the page that shows the state rebuilds: the rest of the panel does not repaint under
         * the person for something that happened elsewhere. */
        if ((bits & ((1u << HB_EV_PERM_CHANGED) | (1u << HB_EV_SCOPE_CHANGED))) && s_cur_page == s_settings) {
            hb_ui_refresh_settings();
        }
        if (bits & ((1u << HB_EV_APP_CRASHED) | (1u << HB_EV_PERM_DENIED))) {
            if (s_cur_page == s_home && s_home) {
                hb_input_indev_cancel_press();
                lv_obj_clean(s_home);
                hb_screen_home_build(s_home);
            }
        }
    }
}

/* Q574: the launcher pages, so a page turn has to rebuild the page it turns to. One function, the same two calls the
 * crash path makes, rather than a second copy of "clean it and build it" in the launcher. */
void hb_ui_rebuild_home(void)
{
    if (s_cur_page != s_home || !s_home) return;
    /* The destruction half of the same rule: a page turn rebuilds the launcher and puts the ring on the first card, and a
     * press still down is bound to the card that started it (Q724). */
    hb_input_indev_cancel_press();
    lv_obj_clean(s_home);
    hb_screen_home_build(s_home);
}

/* Q884: the launcher's pages are the app groups, and a frame of page 3 has to be page 3. The harness builds the
 * home page once at init, before a scene's knobs are in the environment, so a scene that named a page drew page one
 * under its own name. This is the same pair the event tick runs when the launcher has to be rebuilt - clean the box
 * and build it again - exposed so the harness can ask for it after the knob rather than before. It decides
 * nothing: the page comes from the same build that draws the launcher for a person. */
void hb_ui_home_rebuild(void)
{
    if (!s_home) return;
    lv_obj_clean(s_home);
    hb_screen_home_build(s_home);
}

void hb_ui_init(void)
{
    hb_theme_init();
    s_root = lv_screen_active();
    lv_obj_clean(s_root);
    lv_obj_set_style_bg_color(s_root, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    s_bar = hb_status_bar(s_root);
    lv_obj_align(s_bar, LV_ALIGN_TOP_MID, 0, 0);
    /* Item 10: where the back control lives, chosen by panel. A panel with a header band carries it there; a
     * panel without one (240x135) has no page chrome at all except the status row, so the row's left end is the
     * only place it can be on every page of that panel. That is the same corner the header uses, and it costs
     * the row twelve pixels rather than a page its content line - the smallest screen has the least height and
     * the most width to spare. Inside the row, it is invisible wherever the row is (the launcher, the boot
     * scenes, the lock overlay), so a page with nowhere to go back to shows no back control. */
    if (hb_ui_header_in_box()) {
        lv_obj_t *left = NULL;
        for (uint32_t i = 0; i < lv_obj_get_child_count(s_bar); i++) {
            lv_obj_t *ch = lv_obj_get_child(s_bar, (int32_t)i);
            if (ch && lv_obj_get_user_data(ch) && !strcmp((const char *)lv_obj_get_user_data(ch), "left")) {
                left = ch;
                break;
            }
        }
        /* The bar's 14 px left pad is what pays for the control: the row keeps its items and the corner gains a
         * chevron, which is the trade the panel can afford. Paid out of the right cluster instead, the chevron
         * shed the battery percentage and the storage tag - facts an operator reads - to say "back". */
        lv_obj_set_style_pad_left(s_bar, 3, 0);
        lv_obj_t *bk = hb_ui_back_control(left, 12, "status");
        if (bk) lv_obj_move_to_index(bk, 0);
    }

    s_content = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_content);
    // The status bar is 34 px and the dock it used to share the panel with is
    // hidden for good. The content box used to reserve 74 px for that dock,
    // which is why every app page was 74 px taller than the space it had and
    // pushed its action bar and activity strip off the bottom of the screen.
    // Heights here are pixels from the panel, not percentages with arithmetic on
    // them: lv_pct(100) - 34 is pct(66), not "the panel minus the status bar",
    // because the percentage is a tagged value. That is how the content box came
    // to be 158 px on a 240 px panel while the code read as if it subtracted the
    // status bar.
    /* D149: one container, not two. s_content is the page host: it starts at the strip's own drawn height and it
     * holds the pages, so there is no second container to disagree with it about where content starts. The number it
     * used to be placed by was page_budget().status - 34 px - while the strip draws 13, and the 21 px between them was
     * a band no page could use and every page paid for: the notice band's three failed attempts, the glyph and the
     * fold all sat in that gap. The strip's height is the truth because it is the only one of the two that is drawn. */
    const int32_t status_h = HB_STRIP_H;
    lv_obj_set_size(s_content, lv_pct(100),
                    (lv_coord_t)(lv_display_get_vertical_resolution(NULL) - status_h));
    lv_obj_align(s_content, LV_ALIGN_TOP_MID, 0, (lv_coord_t)status_h);
    lv_obj_clear_flag(s_content, LV_OBJ_FLAG_SCROLLABLE);

    // The launcher owns the whole panel: it is a child of the screen, not of the
    // content container, because its header and footer are the bands the other
    // pages get from the shared chrome.
    // One focus group for the whole UI. Created before the launcher so its tiles
    // can join as they are built; the input device is attached at the end.
    s_group = lv_group_create();
    lv_group_set_wrap(s_group, true);

    s_home = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_home);
    /* The launcher starts below the strip, and the strip's height is the strip's own constant rather
     * than page_budget()'s status: the budget describes a content page's chrome, and the launcher is
     * the one page that draws its own bands. Read from the budget it came back 0 and the page covered
     * the strip it was supposed to sit under. */
    lv_obj_set_size(s_home, lv_pct(100),
                    (lv_coord_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H));
    lv_obj_set_pos(s_home, 0, HB_STRIP_H);
    hb_screen_home_build(s_home);

    s_app = lv_obj_create(s_content);
    lv_obj_remove_style_all(s_app);
    lv_obj_set_size(s_app, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(s_app, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_flex_flow(s_app, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_app, 0, 0);
    lv_obj_set_style_pad_row(s_app, 0, 0);
    lv_obj_clear_flag(s_app, LV_OBJ_FLAG_SCROLLABLE);
    s_app_header = hb_ui_header(s_app, "APPLICATION", "SYSTEM", HB_C_TXT2,
                                &s_app_title, &s_app_chip, &s_app_axes);
    // A panel with no room for a header lets the app box carry the name, the
    // claim and the axes. Hidden, not deleted: the labels still hold the strings
    // the box reads, so there is one copy of each fact and one owner.
    if (header_variant() == HDR_NONE) lv_obj_add_flag(s_app_header, LV_OBJ_FLAG_HIDDEN);
    s_app_workspace = hb_ui_workspace(s_app);
    s_app_actions = hb_ui_action_bar(s_app);
    s_app_activity = hb_ui_activity(s_app);

    s_settings = lv_obj_create(s_content);
    lv_obj_remove_style_all(s_settings);
    /* The settings page's objects are the sheet page the build creates inside the column (hb_sheet_page_begin):
     * the rows are that page's children, and this container holds nothing and draws nothing. It kept the column's
     * own rectangle anyway, so the record had two identical full-page boxes side by side and every row of the page
     * beside an empty twin - 45 findings on a tall board, all of them that pair. This object is the token that says
     * which page is current; a token that draws nothing claims no pixels. page_show() still shows and hides it, and
     * the rows keep the parent they already had. */
    lv_obj_set_size(s_settings, 0, 0);
    lv_obj_add_flag(s_settings, LV_OBJ_FLAG_HIDDEN);
    /* Q715: the page is built when it is shown, not at boot. It draws on a hosted sheet page above the screen, and a
     * page built here would be drawn over the launcher before anyone opened it. */

    s_caps = lv_obj_create(s_content);
    lv_obj_remove_style_all(s_caps);
    lv_obj_set_size(s_caps, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(s_caps, LV_OBJ_FLAG_HIDDEN);

    if (s_app_chip) {
        lv_obj_add_flag(s_app_chip, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_app_chip, app_chip_cb, LV_EVENT_CLICKED, NULL);
    }


    const bool locked = hb_lock_is_set();
    if (locked) hb_ui_show_lock(false);
    else page_show(s_home);
    hb_display_attach_group(s_group);
    /* Start the cursor on the first tile that can open, so a board with an encoder has something
     * focused the moment the launcher appears - but only when the launcher is what is up. With the
     * lock showing, this focused a tile behind the overlay: the lock page had already put the cursor
     * on its own pad (screen_lock.c), and this took it away to an object the overlay hides, so LVGL
     * delivered every turn and press to something invisible and the screen took no input at all
     * ((Q635, closed)). The lock page owns its own focus. */
    if (locked) hb_lock_ui_focus();
    else {
        lv_obj_t *first = hb_screen_home_first();
        if (first) lv_group_focus_obj(first);
    }
    s_tick = lv_timer_create(tick_cb, 500, NULL);
    events_subscribe();   /* Q477: the bus has a consumer from here on */
    (void)s_tick;
    hb_status_bar_refresh(s_bar);
}

void hb_ui_boot(void)
{
    /* Q706: a boot page is an overlay the shell owns, and the one it replaces is removed here rather than left under
     * it: the page it covered was already invisible, so a second boot page was a page nobody could count. */
    if (s_boot) { lv_obj_del(s_boot); s_boot = NULL; }
    hosted_end();
    lv_obj_t *boot = lv_obj_create(s_root);
    lv_obj_remove_style_all(boot);
    lv_obj_set_size(boot, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(boot, 0, 0);
    // The launcher is already up at this point, and it was left visible under the
    // boot page: on the 170 px panel its "NO SCOPE SET" line was drawn into the
    // boot footer's rows, so two pages were on the screen at once. The lock screen
    // hides the launcher the same way; the boot page must too.
    hide_all_pages();
    /* The boot page covers the whole panel, so the strip goes with the pages: a strip left visible
     * underneath is a strip nobody can see, and the frame record reads whether the badge is on the
     * glass. Hiding it here - in the scene that covers it - keeps that fact the same one the drawing
     * uses. The launcher and the app pages clear it in page_show(). */
    if (s_bar) lv_obj_add_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    hb_screen_boot_build(boot);
    s_boot = boot;
}

void hb_ui_tick(void) { tick_cb(NULL); }

/* Q834: the refusal note, pinned. It used to be the first child of the scrolling page, so a person who had scrolled to
 * the management card and pressed a switch either saw the sentence (and lost their place) or kept their place (and never
 * saw it). It is now a strip in the content area, ABOVE the scroller and not part of it: the page keeps its position and
 * the sentence is on the glass over it. The strip is an overlay - it does not take height from the page, so the page the
 * person was reading is not pushed down - and its height comes from the panel rather than from the sentence, because a
 * three-line banner is most of a 240x135. */
static lv_obj_t *s_notice, *s_notice_label;

/* The band lives in the page it labels (see hb_ui_settings_notice_at), so the page's deletion takes the band with it
 * and the pointers the shell keeps have to go too: a band measured after the tree lost it would report the height of
 * an object nobody can see. */
static void notice_deleted_cb(lv_event_t *e)
{
    if (lv_event_get_target(e) != s_notice) return;
    s_notice = NULL;
    s_notice_label = NULL;
}

void hb_ui_settings_notice(const char *text, const char *short_text)
{
    if (!s_content) return;
    if (!text || !text[0]) {
        if (s_notice) lv_obj_add_flag(s_notice, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const bool short_panel = lv_obj_get_height(s_content) > 0 && lv_obj_get_height(s_content) < 160;
    if (s_notice == NULL) {
        /* D146: the band belongs to the page, not to the shell column the page sits in. s_content starts below the
         * strip and above the page's head, so a band parented to it can only be placed either outside its own parent
         * (the 2 px C1 reported) or on top of the head (the title collision the second attempt produced). The page
         * host - the body's own parent - is the box that actually holds the head, the body and now the band. */
        s_notice = lv_obj_create(lv_obj_get_parent(s_content));
        lv_obj_remove_style_all(s_notice);
        lv_obj_set_width(s_notice, lv_pct(100));
        lv_obj_set_style_bg_color(s_notice, hb_hex(HB_C_WARN), 0);
        lv_obj_set_style_bg_opa(s_notice, LV_OPA_COVER, 0);
        lv_obj_add_event_cb(s_notice, notice_deleted_cb, LV_EVENT_DELETE, NULL);
        s_notice_label = lv_label_create(s_notice);
        lv_obj_set_width(s_notice_label, lv_pct(100));
        /* The face the band is sized from, and the page's own gutter rather than a literal: the sentence was drawn in the
         * inherited face, larger than the band, and hard against the left edge. */
        lv_obj_set_style_text_font(s_notice_label, hb_font_for_cell(5), 0);
        lv_obj_set_style_pad_left(s_notice_label, 5, 0);
    }
    lv_obj_set_pos(s_notice, 0, 0);
    /* The height comes from the sentence, and the sentence is chosen by what fits: the long form if it fits in a third
     * of the panel, the short form otherwise. A strip that ends in dots looks like it said something, and one that
     * clips hides the cut - so neither is allowed to happen silently. */
    lv_obj_set_style_pad_all(s_notice, short_panel ? 2 : 4, 0);
    lv_label_set_long_mode(s_notice_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(s_notice_label, LV_SIZE_CONTENT);
    lv_label_set_text(s_notice_label, text);
    lv_obj_set_height(s_notice, LV_SIZE_CONTENT);
    lv_obj_update_layout(s_notice);
    const int32_t cap = lv_obj_get_height(s_content) / 3;
    if (lv_obj_get_height(s_notice) > cap && short_text && short_text[0]) {
        lv_label_set_long_mode(s_notice_label, LV_LABEL_LONG_CLIP);
        lv_obj_set_height(s_notice_label, 22);
        lv_label_set_text(s_notice_label, short_text);
        lv_obj_set_height(s_notice, 26);
        lv_obj_update_layout(s_notice);
    }
    lv_obj_clear_flag(s_notice, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_notice);
    lv_obj_update_layout(s_notice);
}

#ifdef HB_HOST_BUILD
/* Q834: the harness reads the notice from the object that holds it. A walk for labels starting "refused" counted the
 * long sentence and not the short one, and reported a page that was showing its refusal as saying nothing. */
const char *hb_ui_settings_notice_text(void)
{
    if (!s_notice || lv_obj_has_flag(s_notice, LV_OBJ_FLAG_HIDDEN)) return NULL;
    return s_notice_label ? lv_label_get_text(s_notice_label) : NULL;
}
#endif

/* D146: how tall the band is, asked of the band. The page reserves exactly this many pixels for it, so the two numbers
 * cannot disagree. They did on the 135 px panel: the page reserved the face plus six (13) while the band drew the face
 * plus its two-pixel padding (11). */
int hb_ui_settings_notice_height(void)
{
    if (!s_notice || lv_obj_has_flag(s_notice, LV_OBJ_FLAG_HIDDEN)) return 0;
    return (int)lv_obj_get_height(s_notice);
}

void hb_ui_settings_notice_at(lv_obj_t *anchor_obj, const char *text, const char *short_text, int band_h)
{
    hb_ui_settings_notice(text, short_text);
    if (!s_notice || !anchor_obj) return;
    lv_obj_update_layout(s_notice);
    /* The band is the notice's own space, so the sentence has to fit it: the long form is used when it fits, and the
     * short form when it does not, rather than letting the strip grow into the body it is meant to leave alone. */
    if (band_h > 0 && lv_obj_get_height(s_notice) > band_h && short_text && short_text[0]) {
        lv_label_set_long_mode(s_notice_label, LV_LABEL_LONG_CLIP);
        lv_obj_set_height(s_notice_label, band_h - 4);
        lv_label_set_text(s_notice_label, short_text);
        lv_obj_set_height(s_notice, band_h);
        lv_obj_update_layout(s_notice);
    }
    /* D146 says the band belongs to the page, and here it becomes the page's child: as a child of the screen it was a
     * sibling of the column and of the page, so the record had the band, and the sentence in it, drawn in the same
     * pixels as two containers that hold the page - four findings on every board, on the refusal scene only. The page
     * exists by now (this runs from the build, after the page and its body), and the alignment below puts the band
     * back on the body's top edge, so it is in the same place on the glass. */
    lv_obj_t *page = lv_obj_get_parent(anchor_obj);
    if (page && lv_obj_get_parent(s_notice) != page) lv_obj_set_parent(s_notice, page);
    lv_obj_update_layout(anchor_obj);
    /* Its bottom on the body's top: the band above the body, not over it. */
    lv_obj_align_to(s_notice, anchor_obj, LV_ALIGN_OUT_TOP_MID, 0, 0);
    lv_obj_move_foreground(s_notice);
}

void hb_ui_refresh_settings(void)
{
    if (!s_settings) return;
    /* Q834: the rebuild put the page back at the top, so a person who had scrolled to the management card, tapped a
     * switch and waited for the sentence that says what happened was thrown to the top of the page and never saw it.
     * The position belongs to the page, not to the widget that happens to hold the rows: read it before the clean,
     * put it back after the build. The layout is updated first, because a scroll set before the new rows are laid out
     * is clamped against the old height. */
    const int32_t y = lv_obj_get_scroll_y(s_settings);
    lv_obj_clean(s_settings);
    hb_screen_settings_build(s_settings);
    hb_ui_snap_page(s_settings);
    if (y > 0) {
        lv_obj_update_layout(s_settings);
        lv_obj_scroll_to_y(s_settings, y, LV_ANIM_OFF);
        lv_obj_update_layout(s_settings);
    }
}

void hb_ui_show_lock(bool set_mode)
{
    if (s_lock) { lv_obj_delete(s_lock); s_lock = NULL; }
    s_lock = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_lock);
    /* D150: the card is named for what it is, so a hit-area inside it can be told from an object that belongs to
     * nobody. The role is a fact about this object and the checker reads it as one. */
    hb_ui_role(s_lock, "lock-card");
    /* The overlay covers the page column, not the panel. It used to be the whole screen, which put one object
     * over the status strip and over s_content - the column every page lives in - so the overlap rule counted
     * the strip's seven cells and every line of the card against two containers that draw nothing. The strip
     * stays, because it is the shell's and it says LOCKED (Q712); the card starts under it, where the sheet
     * draws it. */
    lv_obj_set_pos(s_lock, 0, HB_STRIP_H);
    lv_obj_set_size(s_lock, lv_pct(100),
                    (lv_coord_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H));
    /* Every page, not only the launcher: the overlay has no background of its own, so whatever page
     * is up shows through the card. Opened from Settings it was the settings rows under the keypad -
     * a page a person who has not yet set a PIN should not be reading behind it. */
    hide_all_pages();
    /* Q706: the overlay has no background of its own, so a hosted page left on the screen would read through it. */
    hosted_end();
    /* The column is empty while the card is up - every page in it was hidden on the line above - and a visible
     * full-panel container with nothing in it is a second box drawn in the same pixels as the card. It is the
     * shell's own state either way: page_show() decides the column's visibility again on the way out. */
    if (s_content) lv_obj_add_flag(s_content, LV_OBJ_FLAG_HIDDEN);
    if (s_caps) lv_obj_add_flag(s_caps, LV_OBJ_FLAG_HIDDEN);
    /* Q712: the strip stays, and it says LOCKED. The sheet draws the lock under the shell's own strip with the word
     * where the scope sits; hiding the strip and drawing a chip in its place was a second strip. */
    if (s_bar) lv_obj_clear_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    hb_status_bar_word("LOCKED");
    /* Only the Settings row asks for set mode, so set mode means it came from there. */
    s_lock_from_settings = set_mode;
    hb_screen_lock_build(s_lock, set_mode);
}

void hb_ui_unlock_done(void)
{
    if (s_lock) { lv_obj_delete(s_lock); s_lock = NULL; }
    /* Every way out of the card comes through here: a PIN that verified, a PIN that was set, and the boot path's
     * own entry. The column was hidden for the card, so it is shown again here rather than left to whichever page
     * page_show() is about to draw - a page that is not the launcher wants the column visible, and a future exit
     * that forgets its page_show() must not leave a person on a panel with nothing on it. page_show() still has
     * the last word: it hides the column again for the launcher, which draws its own bands. */
    if (s_content) lv_obj_clear_flag(s_content, LV_OBJ_FLAG_HIDDEN);
    if (s_bar) lv_obj_clear_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    if (s_lock_from_settings) {
        s_lock_from_settings = false;
        if (s_settings) { hb_ui_refresh_settings(); page_show(s_settings); }
        return;
    }
    page_show(s_home);
}

lv_obj_t *hb_ui_content(void) { return s_content; }
lv_group_t *hb_ui_group(void) { return s_group; }
const char *hb_ui_current_app(void) { return s_cur_app; }

// ------------------------------------------------------- shared app chrome
static void back_cb(lv_event_t *e)
{
    /* Q771 probe: the back control's handler entry, so "the press never arrived" and "the handler ran and did not
     * navigate" are two different prints rather than two theories. Host only, and it comes out when the row closes. */
    (void)e;
    hb_ui_back();
}

lv_obj_t *hb_ui_header(lv_obj_t *parent, const char *title, const char *chip, uint32_t chip_color,
                       lv_obj_t **out_title, lv_obj_t **out_chip, lv_obj_t **out_axes)
{
    // Two rows, by construction. Row one is the way back and the name; row two
    // is the claim's verdict and its two axes. At 170 px a back arrow, a title in
    // the large face and a state chip cannot share a line: the chip used to run
    // off the right edge, so on a narrow panel it moves to row two instead.
    const hdr_variant_t v = header_variant();
    const bool narrow = (v == HDR_NARROW);

    lv_obj_t *h = lv_obj_create(parent);
    lv_obj_remove_style_all(h);
    lv_obj_set_size(h, lv_pct(100), (lv_coord_t)header_height());
    lv_obj_set_flex_flow(h, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(h, 2, 0);
    lv_obj_clear_flag(h, LV_OBJ_FLAG_SCROLLABLE);

    const page_budget_t hb = page_budget(cur_actions_used());
    const header_metrics_t hm = header_metrics(v, hb.axes_rows);

    lv_obj_t *r1 = lv_obj_create(h);
    lv_obj_remove_style_all(r1);
    lv_obj_set_size(r1, lv_pct(100), (lv_coord_t)hm.row1);
    s_hdr_row1 = r1;
    lv_obj_set_style_pad_hor(r1, 14, 0);
    lv_obj_set_flex_flow(r1, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r1, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r1, 10, 0);
    lv_obj_clear_flag(r1, LV_OBJ_FLAG_SCROLLABLE);

    (void)hb_ui_back_control(r1, 24, "header");

    // A short panel (240x135) has 135 px for a status bar, a header and the page.
    // The chip only fits beside the title if the title is in the small face, and
    // a chip that does not fit is a fact that silently leaves the screen.
    const lv_font_t *title_f = (v == HDR_WIDE) ? hb_fonts()->f_lg
                            : (v == HDR_NONE) ? hb_fonts()->f_xs : hb_fonts()->f_sm;
    lv_obj_t *t = hb_label(r1, title, HB_C_TXT, title_f);
    lv_obj_t *c = NULL;
    if (v != HDR_NARROW) {
        c = hb_chip(r1, chip, chip_color);
        lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
    }

    // The verdict and the axes each get a line of their own on a narrow panel.
    // Sharing one line truncated the axes to "EV NONE C..." at 170 px, which
    // drops two of the three facts the line exists to carry.
    lv_obj_t *r2 = lv_obj_create(h);
    lv_obj_remove_style_all(r2);
    lv_obj_set_size(r2, lv_pct(100), (lv_coord_t)(narrow ? hm.row2 : hm.axes));
    s_hdr_row2 = r2;
    lv_obj_set_style_pad_hor(r2, HB_AXES_PAD_H, 0);
    lv_obj_set_flex_flow(r2, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r2, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r2, HB_AXES_GAP, 0);
    lv_obj_clear_flag(r2, LV_OBJ_FLAG_SCROLLABLE);

    if (v == HDR_NARROW) {
        c = hb_chip(r2, chip, chip_color);
        /* The width comes from hb_chip_set_text, which measures the word the
         * chip is actually carrying. Setting it here measured the placeholder. */
        lv_obj_t *cl = lv_obj_get_child(c, 0);
        if (cl) lv_label_set_long_mode(cl, LV_LABEL_LONG_CLIP);
        lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_t *axrow = r2;
    if (v != HDR_WIDE) {
        // Its own line on both the narrow and the short panel: sharing row two
        // squeezed the axes to "EV NONE CF NONE ..." on the 240 px board, which
        // says nothing. The row needs its own flex layout - a label with width 0
        // and flex grow inside a plain container is laid out at zero width and
        // draws nothing at all, which is how the axes line vanished from the
        // 170 px frame while the report still called the frame complete.
        axrow = lv_obj_create(h);
        lv_obj_remove_style_all(axrow);
        lv_obj_set_size(axrow, lv_pct(100), (lv_coord_t)hm.axes);
        s_hdr_axrow = axrow;
        lv_obj_set_style_pad_hor(axrow, HB_AXES_PAD_H, 0);
        lv_obj_set_flex_flow(axrow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(axrow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(axrow, HB_AXES_GAP, 0);
        lv_obj_clear_flag(axrow, LV_OBJ_FLAG_SCROLLABLE);
    }
    lv_obj_t *ax = hb_label(axrow, "", HB_C_TXT2, hb_fonts()->f_xs);
    // Width 0 plus grow: the label takes what the row has left and the dot mode
    // shortens the text. Without the explicit 0 the label sizes itself to its
    // text and overflows the panel, which is how "EV NONE CF NONE GATED" ended up
    // 172 px wide on a 170 px screen.
    lv_obj_set_width(ax, (lv_coord_t)((int32_t)lv_display_get_horizontal_resolution(NULL)
                                      - 2 * HB_AXES_PAD_H - HB_AXES_GAP - HB_AXES_SPACER_W));
    /* On the 170 px panel the axes gets two lines instead of a dot-ellipsis: it
     * carries three facts and the panel has the height to spend. Everywhere else
     * one line, because there the height is the scarce thing. */
    lv_label_set_long_mode(ax, narrow ? LV_LABEL_LONG_WRAP : LV_LABEL_LONG_DOT);
    lv_obj_set_height(ax, (lv_coord_t)(hb.axes_rows * hb_fonts()->f_xs->line_height));
    // The dot-ellipsis is drawn at the label's right edge; without this inset it
    // lands in the 4 px margin and the frame checker is right to call it ink.
    // A spacer, not a padding: a label with width 0 and flex grow takes the whole
    // row, padding and all, and its dot-ellipsis then lands on the last pixel
    // before the panel edge. An 8 px object at the end of the row reserves the gap
    // whatever the label does.
    lv_obj_t *sp = lv_obj_create(axrow);
    lv_obj_remove_style_all(sp);
    lv_obj_set_size(sp, HB_AXES_SPACER_W, 1);
    lv_obj_clear_flag(sp, LV_OBJ_FLAG_SCROLLABLE);

    if (out_title) *out_title = t;
    if (out_chip) *out_chip = c;
    if (out_axes) *out_axes = ax;
    return h;
}

/* Q626 closed: the start an app's view gets, for a harness fixture. The two fixture scenes used to build
 * with hb_app_panel(lv_screen_active(), ...) - straight onto the screen root, over the page that was
 * already up - so 90-body-handoff recorded the home screen's MORE cell and its own row value in the same
 * pixels, and its group held five objects rather than the body alone. A frame with two pages in it is not
 * evidence about either. Emptied here, put on screen here, and the workspace comes back as the parent so
 * no caller names s_app_workspace. */
lv_obj_t *hb_ui_app_page_begin(void)
{
    if (!s_app_workspace) return NULL;
    lv_obj_clean(s_app_workspace);
    if (s_app_activity) lv_obj_clean(s_app_activity);
    page_show(s_app);
    /* The fixtures size their body from the workspace's real height, and a height asked for before the page
     * has been laid out once is the requested one - the same trap the axes band fell into. */
    lv_obj_update_layout(s_app);
    return s_app_workspace;
}

lv_obj_t *hb_ui_workspace(lv_obj_t *parent)
{
    lv_obj_t *w = lv_obj_create(parent);
    lv_obj_remove_style_all(w);
    lv_obj_set_width(w, lv_pct(100));
    lv_obj_set_flex_grow(w, 1);
    // 135 px of panel cannot spend 28 px on workspace padding and still show a
    // panel title and its one line of content.
    const bool shortp = (header_variant() == HDR_NONE);
    /* The box is the only child of the workspace and it draws its own frame, so
     * 14 px of page padding top and bottom was 28 px of a 240 px panel spent on
     * nothing the box does not already do. 8 px keeps it off the header rule. */
    const lv_coord_t dh = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    const bool tight = shortp || dh <= 240;
    lv_obj_set_style_pad_all(w, shortp ? 4 : (tight ? 6 : 8), 0);
    /* The bottom padding is not content. Left in, a page whose panel fills the workspace reports the pad as
     * something below the fold and draws a scrollbar for it: measured at 32bd641, recon and mission both read
     * scroll_bottom 6 on the workspace while mission's body could not scroll at all (maxoff 0), so the six was
     * the workspace's own arithmetic and not either page's content. The bar a person saw there described six
     * pixels of padding, and the rows that really scroll - recon's body, 132 px - draw their own. */
    lv_obj_set_style_pad_bottom(w, 0, 0);
    lv_obj_set_style_pad_row(w, shortp ? 2 : (tight ? 6 : 10), 0);
    lv_obj_set_flex_flow(w, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(w, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(w, LV_SCROLLBAR_MODE_AUTO);
    /* A page that continues below the fold has to say so. The default bar is a
     * hairline in the panel colour and reads as nothing, which made a scrollable
     * page look like a page with a line cut off it. Three pixels of ink on the
     * right edge is the difference between "there is more" and "this is broken".
     * AUTO rather than ON, for the same reason read backwards: a bar on a page with
     * nothing more to scroll to says "there is more" when there is not - the refused
     * application screen drew one under its single sentence and nothing below it. */
    lv_obj_set_style_width(w, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(w, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(w, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(w, 0, LV_PART_SCROLLBAR);
    // A flex item does not shrink below its content unless it is allowed to.
    // Without this the workspace grew past the page on every app that has more
    // panels than the panel is tall, and pushed the action bar and the activity
    // strip off the bottom of the screen instead of scrolling inside its box.
    lv_obj_set_style_min_height(w, 0, 0);
    lv_obj_set_style_max_height(w, lv_pct(100), 0);
    return w;
}

lv_obj_t *hb_ui_action_bar(lv_obj_t *parent)
{
    lv_obj_t *a = lv_obj_create(parent);
    lv_obj_remove_style_all(a);
    lv_obj_set_size(a, lv_pct(100), (lv_coord_t)page_budget(true).actions);
    lv_obj_set_style_pad_hor(a, 14, 0);
    lv_obj_set_flex_flow(a, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(a, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(a, 8, 0);
    lv_obj_clear_flag(a, LV_OBJ_FLAG_SCROLLABLE);
    return a;
}

lv_obj_t *hb_ui_activity(lv_obj_t *parent)
{
    lv_obj_t *act = lv_obj_create(parent);
    lv_obj_remove_style_all(act);
    lv_obj_set_size(act, lv_pct(100), (lv_coord_t)page_budget(true).activity);
    s_activity_lines = page_budget(true).activity_lines;
    lv_obj_set_style_bg_color(act, hb_hex(HB_C_BG2), 0);
    lv_obj_set_style_bg_opa(act, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(act, 1, 0);
    lv_obj_set_style_border_color(act, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_border_side(act, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_pad_all(act, HB_ACTIVITY_PAD_V, 0);
    lv_obj_set_style_pad_row(act, HB_ACTIVITY_ROW_GAP, 0);
    lv_obj_set_flex_flow(act, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(act, LV_OBJ_FLAG_SCROLLABLE);
    return act;
}

/* An app that draws the sheet's own page over the whole panel (the Wi-Fi networks page) takes the shell's app
 * header and strips out of the frame while it is up, so the frame holds one drawing of the page and not two
 * on top of each other. Showing it again puts them back. */
static const char *s_back_declared = "";
/* The place a page says its back control is, when it is not the shell's own (header or status row). The record
 * carries it beside where the control actually is, so a check can tell a control the page put where it said from
 * one that is somewhere it did not declare. Cleared when the page gives the shell's chrome back. */
void hb_ui_declare_back_place(const char *where) { s_back_declared = where ? where : ""; }
const char *hb_ui_back_declared(void) { return s_back_declared; }

/* The flag itself, readable, because the state it names is the one a page can inherit and the audit's item 14 was
 * invisible without it: a frame of the next page is a picture, and "the chrome was still hidden" is a fact the record
 * has to carry. The setter is above the pages that use it; this is the same fact for a reader. */
bool hb_ui_app_chrome_hidden(void) { return s_chrome_hidden; }

void hb_ui_app_chrome_hide(bool hide)
{
    s_chrome_hidden = hide;
    if (!hide) s_back_declared = "";
    if (!s_app) return;
    if (hide) lv_obj_add_flag(s_app, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(s_app, LV_OBJ_FLAG_HIDDEN);
    /* The strip's chevron is chrome too, on the panels whose app page has no header of its own. A page that hides
     * the chrome and draws its own back row must not leave that chevron behind: two back controls on one page is
     * what check_back fails on, and the second one is the chrome the page said it was hiding. Restoring the chrome
     * restores the chevron under the same rule back_follow_page uses: never on the launcher, which is the root. */
    if (s_bar) {
        lv_obj_t *sb = tagged_back(s_bar);
        if (sb) {
            /* Restoring the chrome restores the chevron; a return to the launcher goes through page_show, which
             * hides it under the rule it already had. */
            if (hide) lv_obj_add_flag(sb, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_clear_flag(sb, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

/* A page drawn the sheet's way carries its back control as the last row of its list. The row is the control: it
 * is tagged like the header's, so the record counts it and a harness can find it, and `where` names the place. */
void hb_ui_mark_back(lv_obj_t *o, const char *where)
{
    if (!o) return;
    lv_obj_add_flag(o, HB_BACK_TAG);
    lv_obj_set_user_data(o, (void *)(where ? where : ""));
    /* A page that marks its own back control has taken the job, so the chrome's chevrons go: two controls for one job
     * on one glass is what check_back fails on, and the BLE page showed it - the page is built while the app opens,
     * the shell shows its chrome a moment afterwards, and the hide the page asked for was undone. The rule sits here,
     * where every page that draws its own control passes, instead of in each page's build order. back_follow_page
     * puts the chrome back when the page it shows does not carry one of its own. */
    lv_obj_t *sb = s_bar ? tagged_back(s_bar) : NULL;
    if (sb && sb != o) lv_obj_add_flag(sb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *hc = tagged_back(s_app_header);
    if (hc && hc != o) lv_obj_add_flag(hc, LV_OBJ_FLAG_HIDDEN);
    /* A page that redraws itself builds a new control every time, and the group went on holding the one the redraw
     * deleted: the Wi-Fi and BLE pages poll and rebuild, and the record counted a drawn back control that no press
     * could reach - in_group 0 on app-wifi and app-ble on all five boards, and on recon, which rebuilds on its own
     * press. The control that was just marked is the one the page has now, so it is the one the group holds, under
     * the same rule back_follow_page applies when a page is shown. Asked only while an application is up: the
     * launcher's footer is marked too, and the root has nowhere to go back to. */
    if (s_cur_app[0]) back_in_group_set(o);
}

/* --- the page's own numbers ------------------------------------------------------------------------- */
#define HB_UI_FIELDS_MAX 8
typedef struct { char key[16]; int v; } hb_ui_field_t;
static hb_ui_field_t s_fields[HB_UI_FIELDS_MAX];
static int s_field_n;

void hb_ui_field_clear(void) { s_field_n = 0; }

void hb_ui_field_num(const char *key, int v)
{
    if (!key || !key[0]) return;
    for (int i = 0; i < s_field_n; i++)
        if (!strcmp(s_fields[i].key, key)) { s_fields[i].v = v; return; }
    if (s_field_n >= HB_UI_FIELDS_MAX) return;
    snprintf(s_fields[s_field_n].key, sizeof s_fields[0].key, "%s", key);
    s_fields[s_field_n].v = v;
    s_field_n++;
}

