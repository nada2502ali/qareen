// The widgets ask the ui module two questions - which group is the page's, and which object is the page's exit - and a
// suite that builds the widgets without the shell has to answer them. Both answers are nothing: a suite with no shell
// has no group to join and no exit to keep last, and the code that asks is guarded for exactly that case. This is not a
// stand-in for the shell. A suite that needs the shell's group links hb_ui.c and gets the real one.
//
// It exists because the link, not the compiler, is where this was found: hb_widgets.c began asking for the group when a
// page's actions took their place from the page (Q638), and test_widget_state, which declares hb_widgets.c and not the
// shell, stopped building - so the suites gate was red over a widget suite that had nothing wrong with it.
#include "lvgl.h"
#include "hb_ui.h"

lv_group_t *hb_ui_group(void) { return NULL; }
lv_obj_t *hb_ui_back_object(void) { return NULL; }
