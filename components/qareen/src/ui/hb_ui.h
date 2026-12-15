#pragma once
#include "lvgl.h"
#include "hb_types.h"
#include "hb_boottrust.h"

void hb_ui_init(void);
void hb_ui_rebuild_home(void);   /* Q574: rebuild the launcher after a page turn */
void hb_ui_boot(void);
void hb_ui_show_home(void);
void hb_ui_open_app(const char *id);
/* A screen may replace the top bar's app name with its own string; unset by default, so every app keeps its name. */
void hb_ui_set_app_title(const char *s);
int hb_ui_app_region(void);
int hb_ui_app_region_max(void);
void hb_ui_show_settings(void);
#ifdef HB_HOST_BUILD
/* The settings page object, and a way to press one of its two switches through the callback the button calls. A page
 * whose only press path is a finger has no instrument, and a note row nothing reads back is a surface that rots. */
lv_obj_t *hb_ui_settings_page(void);
void hb_ui_settings_press(const char *what);
#endif
/* The capability register: the list, and the detail page for one claim. */
void hb_ui_show_caps(void);
/* End a scrolling page's visible box on a whole row or a whole line, so the frame
 * never shows a slice of one. Safe to call more than once. */
void hb_ui_snap_page(lv_obj_t *page);
void hb_ui_show_claim(const char *claim_id);
/* The recovery page, for a boot whose manifest is absent, refused or unreadable.
 * Nothing about it is an error path in the sense of a blank screen: it draws, it
 * says why, and any key opens the launcher. */
void hb_ui_show_recovery(hb_boot_state_t st, const char *why);
/* What the boot sequence hands over to: the launcher when the manifest verified,
 * the recovery page otherwise. One place decides, so a screen cannot be skipped
 * by accident on one path and shown on another. */
void hb_ui_after_boot(void);
void hb_ui_back(void);
void hb_ui_app_chrome_hide(bool hide);
/* Q706: a page placed on the active screen. Register one you built yourself; page_begin() makes one and registers it.
 * The shell deletes every hosted page before it shows one of its own, and the delete hook is the only removal there is. */
lv_obj_t *hb_ui_page_begin(void);
/* D147: what an object is, declared where it is created and read by the record. A role is a fact about the object, not
 * a skip the checker grants itself. */
void hb_ui_role(lv_obj_t *o, const char *role);
const char *hb_ui_role_of(const lv_obj_t *o);
/* Pages the shell found on the screen and was never told about: it removed them, and this count is the evidence. */
/* Pages the shell is hosting right now: zero between pages, and anything else is a page that was left alive. */
/* The page the shell is hosting, for a check that has to name its members. */
void hb_ui_mark_back(lv_obj_t *o, const char *where);
void hb_ui_declare_back_place(const char *where);
const char *hb_ui_back_declared(void);
/* Q668 closed: true while the lock page is the visible page. Back asks this, not hb_lock_is_set(). */
bool hb_ui_lock_is_up(void);
void hb_ui_tick(void);
void hb_ui_activity_refresh(void);
/* Height of the status band that runs to the panel edge above every page but the
 * launcher. The frame checker needs it: ink in that band is by design. */
int hb_ui_status_height(void);
/* Height of the activity strip as currently drawn, 0 when it is not. The strip is
 * a band like the status bar: it runs to the panel edge by design. */
int hb_ui_activity_height(void);
lv_obj_t *hb_ui_content(void);
/* The height the app workspace will actually have on this panel, resolved the
 * same way the page resolves it. An app that lays itself out needs this before
 * the page has been laid out once: the workspace still holds the previous
 * page's size when a view is built, so asking the workspace itself returns the
 * last screen's answer. */
int hb_ui_workspace_height(void);

// What each band of the app page costs on this board, in pixels, derived from the
// line boxes. The harness prints it so a frame's numbers can be read rather than
// guessed at.
void hb_ui_budget(int *status, int *header, int *actions, int *activity, int *content);
const char *hb_ui_current_app(void);

// helpers shared by application screens
/* The application header. Two rows by construction: the title row, then the row
 * that carries the claim's one-word verdict and its two axes. On a panel too
 * narrow for a back arrow, a title and a chip on one line, the chip moves down
 * to the second row instead of being clipped. The three labels come back through
 * the out-pointers so a caller sets text without knowing the structure. */
lv_obj_t *hb_ui_header(lv_obj_t *parent, const char *title, const char *chip, uint32_t chip_color,
                       lv_obj_t **out_title, lv_obj_t **out_chip, lv_obj_t **out_axes);

/* On a panel too short for a page header (a 135 px Cardputer) the header is not
 * drawn and the app box's identity strip carries these instead: the app name, the
 * claim's verdict and the three axes. One owner per fact, chosen by panel. */
bool hb_ui_header_in_box(void);
/* Item 10: how many on-glass back controls the page built, and where the last one is. The header's icon is
 * the only one today, and the header is not drawn on a 135 px panel. */
int hb_ui_back_controls(void);
/* Q552 closed: the back control on the application page, and whether the encoder's cycle holds it. */
lv_obj_t *hb_ui_back_object(void);
bool hb_ui_back_in_group(void);
/* Q614: whether this object is a back control, so a reader can count the chrome that is in the group. */
bool hb_ui_is_back(const lv_obj_t *o);
/* The one builder for an on-glass back control, wherever the panel puts it. */
const char *hb_ui_back_where(void);
const char *hb_ui_app_title_text(void);
/* The band's two counters as values only ("NONE / NONE"), for the panels that have no band. */
const char *hb_ui_app_chip_text(void);
const char *hb_ui_app_axes_text(void);
/* The same line before the toolkit shortened it; the frame checker needs both. */
const char *hb_ui_app_axes_want(void);
uint32_t hb_ui_app_chip_color(void);
lv_obj_t *hb_ui_workspace(lv_obj_t *parent);
/* Q626 closed: the page an app's view builds into, emptied, and the app page put on screen. A harness
 * fixture that built on the screen root drew over whatever page was already up, so its frame held two
 * pages and every number read from it was a number about a composite. This hands back the workspace as
 * a parent, so a fixture builds where an app builds and never names a private static. NULL before the
 * UI has been built. */
lv_obj_t *hb_ui_app_page_begin(void);
lv_obj_t *hb_ui_action_bar(lv_obj_t *parent);
lv_obj_t *hb_ui_activity(lv_obj_t *parent);

/* The focus group every focusable screen object joins. */
lv_group_t *hb_ui_group(void);

/* Called by the lock screen when the PIN is accepted, or when a new one is set. */
void hb_ui_unlock_done(void);
void hb_ui_show_lock(bool set_mode);

/* Rebuild the settings page in place after a toggle. */
void hb_ui_refresh_settings(void);

/* The page's own numbers, recorded as fields rather than left to be read off the glyphs. A count the sheet draws
 * as a value - four dots of which two are filled - is a fact the page either has or does not, and a comparator
 * that matched it against any '2' on the panel matched a number against a different number. */
void hb_ui_field_clear(void);
void hb_ui_field_num(const char *key, int v);
