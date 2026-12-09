# Item 7, study: a host test runner that reads widget state back

The study step, before any plan or code. What the row says, what the tree actually has, what a host suite can read
back through LVGL, what it costs, and which open rows would close on an assertion instead of a frame.

## What the row says, and where it is already wrong

> No assertion in the tree can read a widget's visibility today: the render harness draws frames and the suites link no
> LVGL, so every claim about what the glass does rests on a rendered frame or on a person looking at it.

The second half is stale. Two suites include the LVGL headers already (`test_app_start.c`, `test_auth_record.c`) because
`hb_ui.h` pulls them in, so the headers are reachable; what is missing is not the include, it is a display and a link.

The first half is right and the evidence is in the harness itself. `host/render/main_render.c` reads widget state on
every frame: `lv_obj_has_flag` nine times, `lv_obj_get_coords` nine, `lv_obj_get_child`/`_count` twenty, `lv_label_get_text`
five, `lv_obj_check_type` seven, plus `lv_obj_update_layout`. Every one of those readings is what a suite would want, and
none of them is reachable from a suite, because the code that reads is compiled into a binary the suites do not link.
That is the instrument-not-in-the-same-build shape in its plainest form: the readings exist, the caller is a frame.

## What a host suite can read back

Through LVGL's own API, with a display port like the harness's (`host/port`), a suite can read:

- **visibility and state**: `lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)`, `lv_obj_is_visible` after a layout pass;
- **geometry**: `lv_obj_get_coords`, `lv_obj_get_x/y/width/height`, and after `lv_obj_update_layout` the placed box rather
  than the requested one - which is what the harness uses to refuse an overlap;
- **text**: `lv_label_get_text`, and with `lv_obj_get_child` the order of a row's children, so "the state word comes
  first" is an assertion rather than a photograph;
- **identity and type**: `lv_obj_check_type`, `lv_obj_get_user_data` (the harness already tags items with strings);
- **style**: `lv_obj_get_style_text_color`, `_bg_opa`, and the rest, so a warn-coloured note is checkable;
- **structure**: `lv_obj_get_child_count`, `lv_obj_get_parent`, `lv_obj_get_screen`.

What it cannot read: whether a glyph rendered correctly, whether a colour is legible to a person, whether a font has the
character, and anything about what the panel physically drew. Those stay frames, and the row should say so - a suite
replaces a frame only where the claim is about state or placement, not about appearance.

## What it costs

LVGL is 311 C files in this tree (`find components/lvgl/src -name '*.c'`). Compiling that per suite is out of the
question: the whole suite run is 61 suites in about 90 seconds today, and one LVGL build is longer than that. So the
cost is an archive built once, and the runner already has the mechanism - the `libs:` line that the nineteen mbedcrypto
suites use, with the absent-archive case a named refusal rather than a skip (Q515, still open: the skip is counted and the exit code does not move).

The cheapest form of that archive is the objects the render build already produces: `obj/*.o` is the harness's own LVGL
build plus the display port. One `ar` step and a `libs: lvgl` line, and a suite gets the same LVGL the frames are drawn
with - the same build as the thing it measures, which is the rule this tree has now written down twice.

The second cost is a display per suite, and the study corrected its own first guess here: `host/port` holds only
`rtos_host.c`. The display is created inside the render binary - `main_render.c:1284`, `lv_init()` then
`lv_display_create(W, H)` and the flush callback that follows - so there is no shared port to call, and a suite that
copies those twenty lines would be the fixture that builds its own precondition. The plan has to move that setup into a
file both the harness and the suites call, so a suite draws through the same display path the frames do.

## Which open rows would become assertable

The row names three; the study finds more, and the honest answer to "most of them?" is: most of the *widget-state* ones,
not most of the queue.

- **a closed finding, the owner mark** - closed tonight on a frame-path check in the renderer. With a suite it is three lines: build
  the bar with no radio, squeeze, refit, assert `lv_obj_has_flag(owner, HIDDEN)`. The frame check stays as the board
  evidence; the suite is what makes it cheap to keep.
- **Q266 closed, Q299 closed, Q306** - the three the row names: each is a claim about what a row shows, and each is currently a frame.
- **Q282 closed, the shed step with no item** - a counter today (`hb_strip_missing_steps`), readable as a suite assertion on a
  deliberately incomplete bar.
- **a closed finding, the page's word** - closed tonight by moving the word into `hb_log_state_word()`. That move is the pattern this
  row generalises: a value the page draws, read by the suite that asserts it.
- **The refusal band (05-refuse-\*, six frames)** - each asserts a sentence on a page; each is a label read.
- **Item 8, the 135 px panel and its fifteen pages** - "the page loses a row" becomes a geometry assertion per page.
- **Item 10 and GUI patterns 3, 4, 5, 6** - Back always visible, selection, marquee state, refused rows: all state or
  position, none of them appearance.
- **Q307, where a value sits** - closed at `d630462` by a frame check; a suite would assert the same box.

That is nine rows plus two blocks of work, against 43 open. So: the row is worth more than its position for the widget
rows, and it does not move the rest - a frame still proves what a person would see, which is the right evidence for a
page.

## What the study says the plan has to settle

1. Where the archive comes from: the render build's objects, or a separate `make -C host/tests lvgl`. The first is
   cheaper and guarantees the same build; the second is what mbedcrypto does and keeps the render build out of the
   suite's critical path.
2. Whether a suite owns a screen per test or the runner hands one out. A screen per test is simpler to reason about and
   costs a display init per suite.
3. What the runner does when the LVGL tree is absent (a bare archive has none): the same named refusal as mbedcrypto,
   never a skip, per Q515.
4. Which frame checks move into suites and which stay frames, decided per claim rather than per page, so the sweep keeps
   proving appearance and the suites prove state.
