// deps: ../../components/qareen/src/core/hb_log.c ../../components/qareen/src/core/hb_bootfault.c ../../components/qareen/src/ui/hb_widgets.c ../../components/qareen/src/ui/hb_theme.c ../../components/qareen/src/ui/hb_icons_sheet.c ../../components/qareen/boards/hb_board_profile.c ../../components/qareen/src/ui/fonts/lv_font_montserrat_5.c ../../components/qareen/src/ui/fonts/lv_font_montserrat_7.c ../../components/qareen/src/ui/fonts/lv_font_hb_12.c ../../components/qareen/src/ui/fonts/lv_font_hb_14.c ../../components/qareen/src/ui/fonts/lv_font_hb_ar_14.c ../tests/stub_hal.c ../tests/stub_ui.c ../../components/qareen/src/ui/hb_ui.c
// libs: lvgl
// Item 7: a suite that reads widget state back through LVGL, on the same display the frames are drawn through.
//
// The first customer is a closed finding: the owner mark must be hidden at the final full-width refit when no radio is held. Until
// this runner existed that claim could only be made by a frame, and a frame cannot show a hide that changed nothing.
//
// The suite asserts state, not appearance. Whether the mark's one letter is legible at 22 px is still a frame's job -
// the split the row-7 study named.
//
// The squeeze is an environment read (hb_hal_strip_reserve_px, harness only), so the suite has to set it: a bar that
// fits sheds nothing, the owner step is never reached, and the assertion would pass on both the fixed tree and the
// broken one. The reach guard below is what keeps that from happening silently - at this squeeze the fit is still
// shedding after the owner step, so the owner step ran.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "lvgl.h"
#include "hb_host_display.h"
#include "hb_log.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_types.h"
#include "hb_hal.h"
#include "hb_sys.h"

/* The two HAL facts the strip reads, and nothing else. The stubs gate records this file as a reasoned harness: the strip
 * asks which radio is held (none, in a suite) and how much width to take away (the test sets it). */
const char *hb_hal_radio_owner(void) { return NULL; }
int hb_hal_strip_reserve_px(void)
{
    const char *v = getenv("HB_STRIP_SQUEEZE");
    return v ? atoi(v) : 0;
}
/* The other device facts the bar reads: a suite has no radio, no simulated mode, no RTC and no layout recorder. */
bool hb_hal_simulated(void) { return false; }
bool hb_hal_strip_tag_hidden(void) { return true; }
hb_radio_mode_t hb_hal_radio_mode(void) { return HB_RADIO_IDLE; }
void hb_lay_add(const char *what, const lv_area_t *a, int text_w, uint8_t kind, uint8_t trunc)
{ (void)what; (void)a; (void)text_w; (void)kind; (void)trunc; }
static const hb_sys_state_t s_sys_zero;
const hb_sys_state_t *hb_sys_state(void) { return &s_sys_zero; }
const char *hb_sys_time_str(void) { return "00:00"; }

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* Wide enough that the fit must shed past the owner mark: the clock goes too. Narrower squeezes clear before the owner
 * step is reached, which is how the first version of this suite proved nothing. */
#define SQUEEZE_PX 260

int main(void)
{
    if (!hb_host_display_init(320, 240)) { printf("  FAIL no host display\n"); return 1; }
    hb_log_init();
    hb_theme_init();

    lv_obj_t *scr = lv_screen_active();
    lv_obj_t *bar = hb_status_bar(scr);
    if (!bar) { printf("  FAIL the status bar was not built\n"); return 1; }
    lv_obj_update_layout(scr);

    int hidden = -1, compacted = -1;
    hb_strip_owner_state(&hidden, &compacted);
    check("the bar has an owner mark at all", hidden != -1);

    char sq[8];
    snprintf(sq, sizeof sq, "%d", SQUEEZE_PX);
    setenv("HB_STRIP_SQUEEZE", sq, 1);
    hb_strip_refit();
    lv_obj_update_layout(scr);

    /* Reach guard: the fit is still shedding after the owner step, so the step ran and the two checks below are about
     * something that happened. The clock is the last thing the bar gives up. */
    check("the squeezed fit ran past the owner step (the clock had to go too)",
          !hb_strip_item_visible("clock"));

    hb_strip_owner_state(&hidden, &compacted);
    /* a closed finding: a hidden item frees no width, so shedding it cannot help the bar fit. The step skips it, and - this is the
     * fault - it records no change, so the next pass's restore has nothing to undo on it. */
    check("the fit does not compact the owner mark while the state has it hidden", compacted == 0);

    /* Put the bar back to full width. This is the refit that used to un-hide the mark: the restore cleared HIDDEN on an
     * item it had been told this pass had hidden, when in fact the state had hidden it and the pass had only compacted
     * it. */
    unsetenv("HB_STRIP_SQUEEZE");
    hb_strip_refit();
    lv_obj_update_layout(scr);

    hb_strip_owner_state(&hidden, &compacted);
    check("the owner mark is hidden at the final full-width refit with no radio held", hidden == 1);
    check("and it is back to its full width there", compacted == 0);

    if (s_fail)
        printf("  owner_hidden=%d owner_compacted=%d\n", hidden, compacted);
    printf("test_widget_state: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
