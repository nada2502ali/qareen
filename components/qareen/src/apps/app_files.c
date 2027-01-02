#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_session.h"
#include <esp_timer.h>
#include "hb_widgets.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <dirent.h>
#include <sys/stat.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>

#ifndef NAME_MAX
#define NAME_MAX 255
#endif

static lv_obj_t *s_body;
static lv_obj_t *s_page;
static lv_obj_t *s_parent;
/* Rows whose name this face cannot draw, counted in the walk that draws them: the note above the list is drawn
 * from the same count the rows came from, so the two cannot disagree. */
static unsigned s_hidden;
/* The height the page gave the body, from the same call that sized it: the object's own height is its content,
 * not the window a person sees, so a note sized against it would always believe there is room. */
static int s_body_px;
/* What the walk found, so the page can say it: the listing's own count row and the empty state are drawn from the
 * walk's numbers rather than from a second pass over the directory. */
static int s_shown, s_total, s_unread;

/* A name on the card can be NAME_MAX bytes. The fit loop appends "..." and the extension to it, so the
 * buffer has to hold a whole name plus those: it was 64, which meant a long name lost the extension - the
 * one part fit_name exists to keep - and the target compiler refused the file outright for it
 * (-Wformat-truncation, which no host gate sees because no host gate compiles this page). */
#define FIT_MAX (NAME_MAX + 16)
_Static_assert(FIT_MAX >= NAME_MAX + 3 + 7, "the fit buffer must hold a whole name, an ellipsis and an extension");

/* A filename carries its meaning in its last few characters as well as its first: a row that shortens
 * "assessment-2026-12-08T0112.pcap" to "assessment-2026-12-0..." has lost the only part that says what kind
 * of file it is. So the stem shortens and the extension stays. The box is measured from the row's own
 * geometry - the body's width less the value's width and the label's padding - rather than from a character
 * count, because a character count is not a width. */
static void fit_name(const char *name, lv_coord_t box, char *out, size_t n)
{
    lv_point_t sz;
    lv_txt_get_size(&sz, name, hb_fonts()->f_sm, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    /* The precision is the destination, not the source: the device build compiles with
     * -Werror=format-truncation, and with fit_name inlined into a caller that hands it a field inside a larger
     * object, GCC sizes the source at the whole object and refuses the copy. A copy that cannot exceed the
     * destination cannot truncate. */
    if (box <= 0 || sz.x <= box) { snprintf(out, n, "%.*s", (int)(n - 1), name); return; }
    const char *dot = strrchr(name, '.');
    char ext[8] = "";
    size_t stem = strlen(name);
    if (dot && dot != name && strlen(dot) <= 6) { snprintf(ext, sizeof ext, "%s", dot); stem = (size_t)(dot - name); }
    for (size_t keep = stem; keep > 0; keep--) {
        /* name[keep] is the first byte the cut drops. A byte that is a UTF-8 continuation byte means the cut
         * falls inside a character, and the label would end in a fragment no font can draw - the count is in
         * bytes because snprintf's precision is, and a name is not one byte per character. Those lengths are
         * skipped, so the stem is always a whole number of characters. */
        if (((unsigned char)name[keep] & 0xC0u) == 0x80u) continue;
        char t[FIT_MAX];
        snprintf(t, sizeof t, "%.*s...%s", (int)keep, name, ext);
        lv_txt_get_size(&sz, t, hb_fonts()->f_sm, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (sz.x <= box) { snprintf(out, n, "%.*s", (int)(n - 1), t); return; }
    }
    snprintf(out, n, "%.*s", (int)(n - 1), ext[0] ? ext + 1 : name);
}

/* The listing is sorted before it is drawn.
 *
 * readdir returns entries in the filesystem's own order: name-hash order on a card with a directory index, creation
 * order on tmpfs. So the same folder drew different names in different rows on different machines, and the frame that
 * measures this page differed by the filesystem it was rendered on rather than by the tree - 520 of 520 identical
 * here and a red frame baseline on the runner, for a difference the tree did not contain. The same defect reaches a
 * person: a list that reorders itself between boots because the card hashes differently is worse than one sorted by
 * name.
 *
 * One walk collects what it can hold, the collected entries are sorted, and the rows are drawn from that - so the
 * totals still come from the walk that draws, and the count and the rows cannot disagree. When the folder holds more
 * than can be collected the page says the order is not alphabetical: a sorted prefix presented as "sorted" would be
 * the same defect in a new place.
 */
/* The page draws the first fourteen entries in name order, and it finds them in one walk.
 *
 * readdir returns entries in the filesystem's own order: name-hash order on a card with a directory index, creation
 * order on tmpfs. So the same folder drew different names in different rows on different machines, and the frame that
 * measures this page differed by the filesystem it was rendered on rather than by the tree - 520 of 520 identical here
 * and a red frame baseline on the runner, for a difference the tree did not contain. The same defect reaches a person:
 * a list that reorders itself between boots because the card hashes differently is worse than one sorted by name.
 *
 * The bound is the rows, not the directory: this keeps the fourteen smallest names it has seen, in order, so what is
 * drawn IS the alphabetical start of the folder and the count row's "14 of 25 shown" is a true sentence about a sorted
 * list. Holding 512 entries instead would be 512 whole names - 130 KB of static RAM, on a board with 320 - and holding
 * 512 cut names loses the extension the hidden-entry row draws, which is how the first cut of this change broke
 * check_utf8names: the Arabic name is 45 bytes and a 40-byte key cut ".txt" off it.
 */
#define HB_FILES_ROWS 14
typedef struct {
    char name[NAME_MAX + 1];
    uint32_t size;
    uint8_t is_dir;
} files_entry_t;
static files_entry_t s_entries[HB_FILES_ROWS];
static int s_kept;

/* Insert one entry into the sorted rows, keeping the smallest HB_FILES_ROWS names. */
static void keep_entry(const char *name, uint32_t size, bool is_dir)
{
    if (s_kept == HB_FILES_ROWS && strcmp(name, s_entries[HB_FILES_ROWS - 1].name) >= 0) return;
    int at = s_kept < HB_FILES_ROWS ? s_kept : HB_FILES_ROWS - 1;
    while (at > 0 && strcmp(name, s_entries[at - 1].name) < 0) {
        s_entries[at] = s_entries[at - 1];
        at--;
    }
    snprintf(s_entries[at].name, sizeof s_entries[at].name, "%s", name);
    s_entries[at].size = size;
    s_entries[at].is_dir = (uint8_t)(is_dir ? 1 : 0);
    if (s_kept < HB_FILES_ROWS) s_kept++;
}

static void list_dir(const char *path, int depth)
{
    DIR *d = opendir(path);
    if (!d) {
        /* Q303 closed: this file draws "Storage is not mounted." for the unmounted case and drew nothing at all for a
         * directory it could not open, which on this page is indistinguishable from an empty folder. */
        hb_sheet_row_static(s_body, "Folder", NULL, "cannot be opened", HB_C_WARN, false);
        return;
    }
    struct dirent *e;
    int shown = 0, total = 0, unread = 0;
    s_kept = 0;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        /* Q303 closed: this buffer cut the name at 24 characters, so an entry with a longer name could not be
         * stat'ed and vanished from the page without a word - the fixture's 30-character pcap was the 25th
         * file in a directory the page called 24. A path is built from the whole name now. */
        char full[512];
        const int fl = snprintf(full, sizeof(full), "%s/%s", path, e->d_name);
        /* A20: an entry this walk cannot read is still an entry. Both skips below used to drop it before total++,
         * so the page's "N of M shown" counted the entries it had managed to read and called that the folder -
         * and a folder whose every entry failed stat said "This folder is empty." about a card with files on it.
         * They are counted now, and said, which is the difference between a list that is short and a list that
         * claims to be complete. */
        if (fl < 0 || fl >= (int)sizeof(full)) { unread++; total++; continue; }
        struct stat st;
        if (stat(full, &st) != 0) { unread++; total++; continue; }
        /* Counted in the walk that draws, so the count and the rows cannot disagree: a second pass over the
         * directory is a second answer. */
        total++;
        keep_entry(e->d_name, (uint32_t)st.st_size, S_ISDIR(st.st_mode));
    }
    closedir(d);

    for (int i = 0; i < s_kept && shown < HB_FILES_ROWS; i++) {
        const files_entry_t *x = &s_entries[i];
        char right[24];
        const bool is_dir = x->is_dir != 0;
        if (is_dir) snprintf(right, sizeof right, "dir");
        else snprintf(right, sizeof right, "%lu B", (unsigned long)x->size);
        /* The label's box: what the body gives the row, less the value and the label's own 8 px inset. */
        lv_point_t vsz;
        lv_txt_get_size(&vsz, right, hb_fonts()->f_sm, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        const lv_coord_t box = lv_obj_get_content_width(s_body) - vsz.x - 8;
        char label[FIT_MAX];
        /* A name the face has no glyphs for would draw as fallback boxes, which reads as a damaged card rather
         * than as a name this build cannot show. The row carries what is true about the entry instead: its type
         * and the number the volume gave it, so two such rows are still two rows. The alias itself is not shown
         * - for a name the codepage cannot represent the driver's alias is a row of underscores, which is an
         * identity and not a label. */
        if (hb_text_first_missing(hb_fonts()->f_sm, x->name)) {
            char ext[8] = "";
            const char *dot = strrchr(x->name, '.');
            if (dot && dot != x->name) {
                size_t k = 0;
                for (const char *c = dot + 1; *c && k + 1 < sizeof ext; c++) {
                    const unsigned char u = (unsigned char)*c;
                    ext[k++] = (u >= 0x20 && u < 0x7F) ? (char)((u >= 'a' && u <= 'z') ? u - 32 : u) : '_';
                }
                ext[k] = 0;
            }
            char alias[16] = "";
            unsigned seq = 0;
            if (hb_hal_storage_alias(path, x->name, alias, sizeof alias)) {
                const char *tilde = strchr(alias, '~');
                if (tilde) seq = (unsigned)strtoul(tilde + 1, NULL, 10);
            }
            s_hidden++;
            if (!seq) seq = s_hidden;   /* no alias to read: the row still gets a number of its own */
            /* A body one row tall cannot afford a note above the rows: the note would be the page and the
             * rows would be behind a scroll. There the row says it itself, and no row is spent on saying it. */
            const char *mark = (s_body_px < 3 * hb_sheet_pitch()) ? "NO NAME " : "";
            if (ext[0]) snprintf(label, sizeof label, "%s#%u .%s", mark, seq, ext);
            else snprintf(label, sizeof label, "%s#%u", mark, seq);
        } else {
            fit_name(x->name, box, label, sizeof label);
        }
        hb_sheet_row_static(s_body, label, NULL, right, is_dir ? HB_C_BLUE : HB_C_TXT2, false);
        shown++;
    }
    /* The subfolder's rows come after the folder's own list rather than between its rows: the entries share one
     * collection, and a recursion from inside the drawing loop would overwrite the list it is walking. */
    if (depth < 1) {
        for (int i = 0; i < s_kept; i++) {
            if (!s_entries[i].is_dir) continue;
            char full[512];
            const int fl = snprintf(full, sizeof full, "%s/%s", path, s_entries[i].name);
            if (fl > 0 && fl < (int)sizeof full) list_dir(full, depth + 1);
        }
    }
    /* Q305 review: the page's own listing owns the top of the page; a nested folder's count is drawn where that
     * folder's rows end, under a subject that says which list it belongs to. Both used to be one call that moved
     * itself to index 0, so the nested row outranked the page's own. */
    /* The page's own listing owns the top of the page and a nested folder's count is drawn where that folder's rows
     * end, under a subject that says which list it belongs to - the same rule the box's two calls carried, in the
     * sheet's rows. A count row is drawn only when it is true (shown < total), so a complete list says nothing. */
    if (depth == 0) { s_shown = shown; s_total = total; s_unread = unread; }
    else if (shown < total) {
        char val[40];
        snprintf(val, sizeof val, "%d of %d shown", shown, total);
        hb_sheet_row_static(s_body, "Subfolder", NULL, val, HB_C_WARN, false);
    }
}

static void page_fill(void);
static void refresh_cb(lv_event_t *e);

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const bool mounted = hb_hal_storage_mounted();

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > SYSTEM > FILES", "FILES", mounted ? "MOUNTED" : "NO CARD");
    s_page = pg.page;
    lv_obj_t *body = pg.body;
    s_body = body;
    s_body_px = pg.body_h;
    s_hidden = 0;
    s_shown = s_total = s_unread = 0;

    /* The action is a row, the sheet's shape for one, and it is the first row on every state: a page whose only action
     * moves with the listing is a page a person has to hunt on. */
    {
        /* The line under REFRESH says what the press does to the card, so it is not drawn when there is no card: "Read
         * the card again" over a NO CARD page is a row describing something that is not there. The row keeps its title
         * and its PRESS value; the sheet draws a row with no description on every page that has nothing to add. */
        lv_obj_t *r = hb_sheet_row(body, "REFRESH", mounted ? "Read the card again" : NULL, "PRESS", HB_C_BLUE, true);
        if (r) { lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, refresh_cb, LV_EVENT_CLICKED, NULL); }
    }
    if (!mounted) {
        /* Q303: the unmounted card is a sentence, not an empty list that reads as a page that failed to load. */
        lv_obj_t *w = hb_label(body, "Storage is not mounted.", HB_C_WARN, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(w, lv_pct(100));
        lv_obj_set_style_pad_left(w, 2, 0);
    } else {
        /* The browser's door: the one-time code a person types into a browser to open a session on this device. It is
         * drawn here because this is the page a person stands in front of when they want a file off the card, and it
         * is drawn only when one is live - an expired code is not a code. */
        {
            const char *code = hb_session_code_shown((uint32_t)(esp_timer_get_time() / 1000));
            if (code) hb_sheet_row_static(body, "Browser code", "type it at http://192.168.4.1/", code, HB_C_BLUE, false);
        }
        list_dir(hb_hal_storage_root(), 0);
        int at = 1;   /* after REFRESH: the count and the note sit above the entries, not above the action */
        if (s_shown < s_total) {
            char val[40];
            snprintf(val, sizeof val, "%d of %d shown", s_shown, s_total);
            lv_obj_t *c = hb_sheet_row_static(body, "This folder", NULL, val, HB_C_WARN, false);
            if (c) lv_obj_move_to_index(c, at);
            at++;
        }
        /* One line, and only when it is true: a person who sees a type and a size with no name deserves to know why
         * rather than guess the card is damaged. Above the entries, because a line under a list that scrolls is a line
         * nobody reads, and a body too short to hold a note and a row says it in the row instead (NO NAME). */
        if (s_hidden && s_body_px >= 3 * hb_sheet_pitch()) {
            /* A sentence, like the other sentences on this page: the fragment named the two things a row carries
             * without saying that they are what the row carries instead of a name. */
            lv_obj_t *note = hb_label(body, "No name: this build shows the type and size.", HB_C_WARN,
                                      hb_font_for_cell(5));
            lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(note, lv_pct(100));
            lv_obj_set_style_pad_left(note, 2, 0);
            lv_obj_move_to_index(note, at);
        }
        /* A20: the count above says how many entries there are; this says why the list is shorter than that. Under
         * the same height guard as the note above, because a body too short to hold a note holds rows instead, and
         * the count row is already honest about the total on its own. */
        if (s_unread && s_body_px >= 3 * hb_sheet_pitch()) {
            char note_txt[64];
            if (s_unread == 1) snprintf(note_txt, sizeof note_txt, "One entry could not be read.");
            else snprintf(note_txt, sizeof note_txt, "%d entries could not be read.", s_unread);
            lv_obj_t *note = hb_label(body, note_txt, HB_C_WARN, hb_font_for_cell(5));
            lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(note, lv_pct(100));
            lv_obj_set_style_pad_left(note, 2, 0);
            lv_obj_move_to_index(note, at);
            at++;
        }
        if (!s_total) {
            /* An empty card and a page that failed to load look the same on a list with no rows: this is the one
             * sentence the box never drew, and it is the page's own empty state. */
            lv_obj_t *w = hb_label(body, "This folder is empty.", HB_C_TXT2, hb_font_for_cell(5));
            lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(w, lv_pct(100));
            lv_obj_set_style_pad_left(w, 2, 0);
        }
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static void refresh_cb(lv_event_t *e) { (void)e; page_fill(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    /* The sheet's page is the whole surface: its head is the page's only header, and the box's panel and bar are gone
     * with it. The walk, the name fitting and the count rule are the box's, unchanged - what changed is where the words
     * go. */
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    s_page = NULL;
    page_fill();
    return s_page;
}

static const hb_app_t APP = {
    .id = "files", .name = "Files", .summary = "Case and export storage browser",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_STORAGE_R, .icon = "files", .view = view,
};

hb_result_t hb_app_files_register(void) { return hb_app_register(&APP); }
