# The input paths, event by event (Q618)

The class the owner named: every input path, for every event, either acts, hands off, or refuses visibly. Nothing gets
swallowed. This is the study behind rule 29 and behind `host/tests/check_input_paths.py`.

## The paths a frame can be driven through

The harness's stub can put four things into the reader (`host/render/stubs.c`): a NEXT key (`\t`), a PRESS key (`\n`), a
BACK key (`\b`), and a detent (`>` / `<`, one tick each way). The reader (`hb_input_indev.c`) then hands the sample to
whichever indevs the board's profile created:

| board | indevs created | events it can physically produce |
|---|---|---|
| cardputer | keypad | NEXT, PRESS, BACK, characters |
| t-embed | encoder | detent, PRESS (the knob) |
| t-embed-cc1101 | encoder | detent, PRESS |
| t-display-s3 | encoder | detent, PRESS |
| t-deck | keypad + encoder | all of them (the trackball declares rotation and the board carries keys) |

## What each path does with each event, measured

Driven on the fixture scene `90-body-handoff`, five events, `delivered=N of N` from the reader:

| board | next | press | back | detent |
|---|---|---|---|---|
| cardputer | scrolls, then steps | reported: nothing (no action on the page) | reported | **swallowed** |
| t-embed | **swallowed** | reported | reported | scrolls, then steps |
| t-embed-cc1101 | **swallowed** | reported | reported | scrolls, then steps |
| t-display-s3 | **swallowed** | reported | reported | scrolls, then steps |

The four bold cells are Q618. None of them can arise from a person on that board: a keypad has no detent and an encoder
has no NEXT key. They are a consistency defect and a harness hazard, and they are a row because the harness can inject
them and the code path will be handed them again.

Two mechanisms, both one line of code each, both of the same shape - the path takes the sample and finds nothing it
recognises:

- **A detent on a keypad board.** The stub sets `ticks`; `keypad_read_cb` reads `o->key`, sees `HB_RK_NONE`, and returns
  without ever looking at the ticks. The detent is gone.
- **A NEXT key on an encoder board.** `encoder_read_cb` sees `o->key != HB_RK_NONE` and, because no keypad indev exists,
  reports it as a press (`data->state = PRESSED`, which LVGL turns into `LV_KEY_ENTER`). ENTER on a body does nothing,
  and a navigation key has become an activation key.

## What the check can see, and what it cannot

It drives NEXT and a detent on every board in the manifests and fails on a delivered event that moved nothing, stepped
nothing and turned no page, unless the scene@board and the event are named in `host/tests/input_paths_debt.txt` with the
row that will fix them. It also fails a line that contradicts itself - `what=nothing` beside `moved=6`, which the sweep
that produced this table found once.

It does not fail PRESS or BACK: a page with no action and a page that is the root can legitimately do nothing, so those
are printed as `silent` and left to a reader. A character on a page with no field is the same. Saying that here is the
point - a green verdict must not imply the check saw everything.
