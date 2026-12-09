# Item 7, plan: a host test runner that reads widget state back

Follows `ITEM-7-STUDY.md` at `f99bc18`. The study settled what is readable and which rows it makes assertable; this is
the design, and the critical review comes next as its own document.

## Two things the study corrected, kept here so they are not rediscovered

The row said no suite links LVGL; two already include the headers, so the include was never the gap - every reading
lives inside the render binary and no suite can call one. And `host/port` holds no display: the display is created inline
at `main_render.c:1284`, so the setup has to move somewhere both callers can reach it. Both are why piece 1 below exists.

## The shape

Three pieces, in this order, because each one is useless without the one before it:

1. **One display setup, in a file both callers use.** `main_render.c:1284` creates the display inline (`lv_init()`,
   `lv_display_create(W, H)`, the flush callback). It moves to `host/port/hb_host_display.c` with the signature
   `lv_display_t *hb_host_display_init(int w, int h)`, and the render binary calls it. A suite calls the same function.
   The point is not tidiness: a suite that copied those lines would be testing a display the frames are not drawn on.
2. **An archive, built once.** LVGL is 311 sources; a per-suite compile is out of the question. The render build already
   produces every object into `obj/`, including LVGL and the display port, so `make -C host/render lvgl-archive` runs
   `ar rcs /tmp/hb-lvgl/libqareen_host.a obj/*.o` after the objects exist. The runner's `libs:` case gains `lvgl`, which
   adds `-I` for the LVGL headers and the archive, exactly as the mbedcrypto case does.
3. **A suite that proves the runner works by failing first.** `host/tests/test_widget_state.c` builds a status bar on a
   host display, squeezes it, and asserts `lv_obj_has_flag(owner, LV_OBJ_FLAG_HIDDEN)` with no radio held. The failing
   direction is the tree before a closed finding fix (`ec0fa91` restored): the same assertion fails there. That makes the runner's
   first use the row it was built for, not a toy.

## The decisions, and why

- **The archive is the render build's objects, not a second LVGL build.** A separate build is what mbedcrypto does, and
  it is right there because mbedtls has its own configure step. LVGL has none, and two builds of it are two builds that
  can drift; the rule this tree keeps arriving at is that the instrument must be in the same build as the thing it
  measures. One cost: the archive depends on the render objects, so `make lvgl-archive` builds `render` first.
- **A screen per suite, not per test.** The runner compiles one binary per suite and runs it once, so a suite is one
  process: create the display at the top of `main`, use it for every case in that file, delete at the end. Per-test
  screens buy isolation a single-process suite does not need.
- **Absent LVGL tree is a named refusal, never a skip.** Q515 is still open on that rule: a skip is a missing
  dependency and not evidence. `make vendor` fetches LVGL; a bare archive has none. The runner says which and exits
  non-zero, in the same words the mbedcrypto branch uses.
- **The display is destroyed in the same function that created it.** A suite that exits without `lv_deinit()` leaks, and
  the next thing that reads it is a person wondering why the suite is slow.

## What moves from frames to suites, and what does not

Moves: a closed finding owner-mark assertion (the frame check stays as the board evidence), Q282 closed's missing-step counter, a closed finding
page word, the six refusal-band sentences, item 8's row arithmetic, item 10's Back row, patterns 3-6, Q307's value
column.

Does not move: anything about appearance - glyph rendering, colour legibility, font coverage, the fit note's legibility
on a 135 px panel. The sweep keeps every frame it has. A suite added here must not delete a frame; the two answer
different questions, and the sweep's 275 frames are the only evidence about what a person sees.

## How the plan fails first, twice

- **The archive path**: with the archive absent and LVGL present, the runner refuses by name and exits non-zero, rather
  than reporting 61 of 61 with one silently unbuilt. Proved by moving the archive aside.
- **The widget assertion**: `test_widget_state.c` red on `ec0fa91`'s `hb_strip_step_action` (the first fix), green at
  head. That is the same mutation that proved the owner-mark gate tonight, reused as the runner's first customer.

## Risks

- **The suite binary grows.** Linking 311 objects makes each suite binary large and the link slower. If the run time
  becomes a problem, the answer is one archive and one link per suite that declares `libs: lvgl`, not a new runner.
- **Two display initialisers could appear.** The render binary must call `hb_host_display_init` and nothing else; the
  `stubs` gate already counts test-local definitions of device symbols, and this is the same shape - a second init is a
  second display path.
- **A suite that asserts a widget's flag can pass on a widget the page never shows.** The assertion is only as good as
  the screen it builds; every suite must build the page through the app's own view function, not a hand-built tree.
