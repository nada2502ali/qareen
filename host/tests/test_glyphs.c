// deps: ../../components/qareen/src/ui/fonts/lv_font_hb_12.c ../../components/qareen/src/ui/fonts/lv_font_hb_14.c
// libs: lvgl
// The sheet draws characters the built-in Montserrat subsets do not carry: U+00B7 in about eighty strings and U+203A
// in all 35 crumbs. The tree's own faces were generated to carry them, and a cmap entry is not the same thing as a
// glyph LVGL can resolve - an offset written the wrong way round, or a glyph id that does not continue where ASCII
// stopped, both leave a codepoint in the list and a box on the glass. So this asks LVGL itself, at the sizes the
// strings are drawn at, and it fails by name and codepoint rather than by a count.
//
// It is not a picture. Nothing in this harness draws a pixel - the panel flush is stubbed - so a frame record holds
// the string whether the glyph resolved or not, which is how this defect survived a week of frame comparisons.
#include <stdio.h>
#include <string.h>
#include "lvgl.h"

extern const lv_font_t lv_font_hb_12;
extern const lv_font_t lv_font_hb_14;

static int s_fail;

static void wants(const lv_font_t *f, const char *face, uint32_t cp, const char *ch)
{
    lv_font_glyph_dsc_t d;
    memset(&d, 0, sizeof d);
    const bool got = lv_font_get_glyph_dsc(f, &d, cp, 0);
    if (!got || d.box_w == 0) {
        printf("FAIL %s: U+%04X %s does not resolve to a glyph (got=%d box_w=%u)\n",
               face, cp, ch, (int)got, (unsigned)d.box_w);
        s_fail++;
        return;
    }
    printf("ok   %s: U+%04X %s resolves, box %ux%u adv %u\n",
           face, cp, ch, (unsigned)d.box_w, (unsigned)d.box_h, (unsigned)d.adv_w);
}

int main(void)
{
    lv_init();
    wants(&lv_font_hb_12, "hb_12", 0x00B7, "\xC2\xB7");
    wants(&lv_font_hb_12, "hb_12", 0x203A, "\xE2\x80\xBA");
    wants(&lv_font_hb_14, "hb_14", 0x00B7, "\xC2\xB7");
    wants(&lv_font_hb_14, "hb_14", 0x203A, "\xE2\x80\xBA");
    /* The control: a character no face can carry must NOT resolve, or the check above proves nothing. */
    {
        lv_font_glyph_dsc_t d;
        memset(&d, 0, sizeof d);
        if (lv_font_get_glyph_dsc(&lv_font_hb_12, &d, 0x4E2D, 0)) {
            printf("FAIL the control resolved U+4E2D, which no face carries - the lookup answers yes to everything\n");
            s_fail++;
        } else {
            printf("ok   the control does not resolve U+4E2D\n");
        }
    }
    printf("test_glyphs: %d failed\n", s_fail);
    return s_fail ? 1 : 0;
}
