#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_boottrust.h"
#include <stdio.h>
#include <string.h>

// The recovery page: what the device knows about the image it is running, in
// words, with the next step. It is the third option in the boot decision, so it
// must never be blank and it must never pretend. Three states, three colours,
// three sentences, and the reason the verifier gave underneath.
//
// Absent is not an error. A board flashed from source carries no manifest, and a
// page that paints that in the alert colour teaches people to ignore the alert.

typedef struct {
    const char *word;
    const char *meaning;
    const char *action;
    uint32_t color;
} rec_copy_t;

static rec_copy_t copy_for(hb_boot_state_t st);

#ifdef HB_HOST_BUILD
/* Q789: the harness's expectation for the recovery frames is read from here, so the words on the glass and the words a
 * checker asks for cannot drift apart. */
const char *hb_screen_recovery_word(hb_boot_state_t st) { return copy_for(st).word; }
const char *hb_screen_recovery_meaning(hb_boot_state_t st) { return copy_for(st).meaning; }
const char *hb_screen_recovery_action(hb_boot_state_t st) { return copy_for(st).action; }
#endif

static rec_copy_t copy_for(hb_boot_state_t st)
{
    switch (st) {
    case HB_BOOT_VERIFIED:
        return (rec_copy_t){ "VERIFIED",
                             "This image is signed for this board.",
                             "Nothing to do. Any key opens the launcher.",
                             HB_C_OK };
    case HB_BOOT_UNVERIFIABLE:
        // Named separately from a refusal: the image may be perfectly good and this
        // device simply has no key to check it with, so the screen must not accuse
        // the image of being wrong.
        return (rec_copy_t){ "UNVERIFIABLE",
                             "This board has a manifest but no key to check it with.",
                             "Provision a key on this device, or flash a build that carries "
                             "none and accept the no-manifest state. Any key opens the launcher.",
                             HB_C_WARN };
    case HB_BOOT_ABSENT:
        return (rec_copy_t){ "NO MANIFEST",
                             "This board carries no update manifest.",
                             "Nothing is wrong: a board flashed from source has none. "
                             "Any key opens the launcher.",
                             HB_C_TXT };
    case HB_BOOT_REFUSED:
        return (rec_copy_t){ "MANIFEST REFUSED",
                             "The manifest on this board is not valid for this image.",
                             "Flash a signed image for this board. Any key opens the launcher.",
                             HB_C_DANGER };
    default:
        return (rec_copy_t){ "NOT CHECKED",
                             "The manifest could not be read.",
                             "Any key opens the launcher.",
                             HB_C_TXT2 };
    }
}

void hb_screen_recovery_build(lv_obj_t *parent, hb_boot_state_t st, const char *why)
{
    const hb_fonts_t *f = hb_fonts();
    rec_copy_t c = copy_for(st);
    const lv_coord_t w = lv_display_get_horizontal_resolution(lv_obj_get_display(parent));
    const lv_coord_t h = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    const int m = (w < 300) ? 6 : 14;
    const int inner = w - 2 * m;

    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *col = lv_obj_create(parent);
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, lv_pct(100), lv_pct(100));
    /* Q781: on the 240x135 panel the column ran 8 px past the page and the last line - the one that says what to do -
     * was cut by 4 px. The type and the words are not what gives way here: the vertical margin and the gaps between the
     * four blocks do. Measured on the cardputer frame: the four line boxes need 122 px and the panel offers 127. */
    lv_obj_set_style_pad_hor(col, m, 0);
    lv_obj_set_style_pad_ver(col, (h < 200) ? 4 : m, 0);
    lv_obj_set_style_pad_row(col, (h < 200) ? 0 : 8, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_clear_flag(col, LV_OBJ_FLAG_SCROLLABLE);

    // The state word is the band that must be readable at arm's length, and the
    // colour is the second signal for anyone who cannot read it at all.
    lv_obj_t *word = hb_label(col, c.word, c.color, f->f_lg);
    lv_obj_set_width(word, inner);
    lv_label_set_long_mode(word, LV_LABEL_LONG_WRAP);

    lv_obj_t *meaning = hb_label(col, c.meaning, HB_C_TXT, f->f_sm);
    lv_obj_set_width(meaning, inner);
    lv_label_set_long_mode(meaning, LV_LABEL_LONG_WRAP);

    // The verifier's own words. Dim, because the sentence above it is the one a
    // person reads first, and specific, because "refused" alone tells nobody
    // whether to reflash or to look at the card.
    if (why && why[0]) {
        lv_obj_t *r = hb_label(col, why, HB_C_TXT2, f->f_xs);
        lv_obj_set_width(r, inner);
        lv_label_set_long_mode(r, LV_LABEL_LONG_WRAP);
    }

    // The next step is body text, not a caption: on a 170 px panel a dim line of
    // four wrapped rows is the first thing people skip, and it is the one line
    // that tells them nothing is broken.
    lv_obj_t *act = hb_label(col, c.action, HB_C_TXT, f->f_sm);
    lv_obj_set_width(act, inner);
    lv_label_set_long_mode(act, LV_LABEL_LONG_WRAP);
}
