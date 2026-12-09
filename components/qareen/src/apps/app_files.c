#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_widgets.h"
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
/* Rows whose name this face cannot draw, counted in the walk that draws them: the note under the list is drawn
 * from the same count the rows came from, so the two cannot disagree. */
static unsigned s_hidden;
/* The height the page gave the body, from the same call that sized it: the object's own height is its content,
 * not the window a person sees, so a note sized against it would always believe there is room. */
static int s_body_px;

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
    if (box <= 0 || sz.x <= box) { snprintf(out, n, "%s", name); return; }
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
        if (sz.x <= box) { snprintf(out, n, "%s", t); return; }
    }
    snprintf(out, n, "%s", ext[0] ? ext + 1 : name);
}

static void list_dir(const char *path, int depth)
{
    DIR *d = opendir(path);
    if (!d) {
        /* Q303 closed: this file draws "Storage is not mounted." for the unmounted case and drew nothing at all for a
         * directory it could not open, which on this page is indistinguishable from an empty folder. */
        hb_app_row(s_body, "Folder", "cannot be opened", HB_C_WARN);
        return;
    }
    struct dirent *e;
    int shown = 0, total = 0;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        /* Q303 closed: this buffer cut the name at 24 characters, so an entry with a longer name could not be
         * stat'ed and vanished from the page without a word - the fixture's 30-character pcap was the 25th
         * file in a directory the page called 24. A path is built from the whole name now. */
        char full[512];
        const int fl = snprintf(full, sizeof(full), "%s/%s", path, e->d_name);
        if (fl < 0 || fl >= (int)sizeof(full)) continue;
        struct stat st;
        if (stat(full, &st) != 0) continue;
        /* Counted in the walk that draws, so the count and the rows cannot disagree: a second pass over the
         * directory is a second answer. */
        total++;
        if (shown >= 14) continue;
        char right[24];
        const bool is_dir = S_ISDIR(st.st_mode);
        if (is_dir) snprintf(right, sizeof(right), "dir");
        else snprintf(right, sizeof(right), "%ld B", (long)st.st_size);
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
        if (hb_text_first_missing(hb_fonts()->f_sm, e->d_name)) {
            char ext[8] = "";
            const char *dot = strrchr(e->d_name, '.');
            if (dot && dot != e->d_name) {
                size_t k = 0;
                for (const char *c = dot + 1; *c && k + 1 < sizeof ext; c++) {
                    const unsigned char u = (unsigned char)*c;
                    ext[k++] = (u >= 0x20 && u < 0x7F) ? (char)((u >= 'a' && u <= 'z') ? u - 32 : u) : '_';
                }
                ext[k] = 0;
            }
            char alias[16] = "";
            unsigned seq = 0;
            if (hb_hal_storage_alias(path, e->d_name, alias, sizeof alias)) {
                const char *tilde = strchr(alias, '~');
                if (tilde) seq = (unsigned)strtoul(tilde + 1, NULL, 10);
            }
            s_hidden++;
            if (!seq) seq = s_hidden;   /* no alias to read: the row still gets a number of its own */
            /* A body one row tall cannot afford a note above the rows: the note would be the page and the
             * rows would be behind a scroll. There the row says it itself, and no row is spent on saying it. */
            const char *mark = (s_body_px < 3 * hb_app_row_h()) ? "NO NAME " : "";
            if (ext[0]) snprintf(label, sizeof label, "%s#%u .%s", mark, seq, ext);
            else snprintf(label, sizeof label, "%s#%u", mark, seq);
        } else {
            fit_name(e->d_name, box, label, sizeof label);
        }
        hb_app_row(s_body, label, right, is_dir ? HB_C_BLUE : HB_C_TXT2);
        if (is_dir && depth < 1) list_dir(full, depth + 1);
        shown++;
    }
    closedir(d);
    /* Q305 review: the page's own listing owns the top of the page; a nested folder's count is drawn where that
     * folder's rows end, under a subject that says which list it belongs to. Both used to be one call that moved
     * itself to index 0, so the nested row outranked the page's own. */
    if (depth == 0) hb_app_list_more_top(s_body, "This folder", shown, total);
    else hb_app_list_more(s_body, "Subfolder", shown, total);
    /* One line, and only when it is true: a person who sees a type and a size with no name deserves to know
     * why rather than guess the card is damaged. */
    if (depth == 0 && s_hidden && s_body_px >= 3 * hb_app_row_h()) {
        /* At the top of the body, where the rows are: a line under a list that scrolls is a line nobody reads,
         * and this one is the only thing telling a person why the row above has no name. */
        lv_obj_t *note = hb_app_note(s_body, "No name: type and size.",
                                     HB_C_WARN);
        if (note) lv_obj_move_to_index(note, 0);
    }
}

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    s_hidden = 0;
    if (!hb_hal_storage_mounted()) {
        hb_app_note(s_body, "Storage is not mounted.", HB_C_WARN);
        return;
    }
    list_dir(hb_hal_storage_root(), 0);
}

static void refresh_cb(lv_event_t *e) { (void)e; refresh(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape: the body takes what the
    // bar leaves and scrolls, instead of a number measured on one board.
    // The bar is built first so its height is measured, not assumed: a bar sized
    // to a number is a number the body was then sized around.
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button(bar, "REFRESH", HB_C_BLUE, refresh_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    s_body_px = body_h;
    lv_obj_t *p = hb_app_panel(parent, "STORAGE", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 1, 0);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "files", .name = "Files", .summary = "Case and export storage browser",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_STORAGE_R, .icon = "files", .view = view,
};

void hb_app_files_register(void) { hb_app_register(&APP); }
