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
#include "hb_scope.h"

lv_group_t *hb_ui_group(void) { return NULL; }
lv_obj_t *hb_ui_back_object(void) { return NULL; }

/* And the two questions the widget now asks about the scope. A suite has no shell and no installed token, so nothing is
 * active and nothing is confirmed - the same answer a page with no scope installed would get. It is a stub and not a
 * link to hb_scope.c for a measured reason: hb_scope.c pulls the token, crypto and event stack, which is an integration
 * suite arriving by link line rather than by decision. The read itself is the thing to fix (it belongs to the page,
 * which should tell the widget the answer); that is a row, not this file. */
bool hb_scope_active(void) { return false; }
bool hb_scope_confirmed(void) { return false; }
