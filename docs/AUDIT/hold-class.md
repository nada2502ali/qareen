# The hold class: a rebuild while a press is in flight

**Which question this answers:** what the defect is, where it lives in the tree, why the fix belongs in the rebuild path
rather than in the page that was caught, and what instrument has to exist before the fix can be called done. Row: Q724,
open, unproven. Found on a board by holding Back with the ring parked on BLE Lab: Wi-Fi Lab opened, which is the first
tile, not the tile the ring was on.

## What happens

1. The ring is parked on a launcher tile. A press is in flight: LVGL holds the pressed object in the input device's
   `act_obj` and has not sent `LV_EVENT_RELEASED` yet.
2. The press's own dispatch runs `hb_ui_back()`, which runs `hb_ui_show_home()`. Read from the tree, `hb_ui_show_home()`
   does **not** rebuild the launcher: it shows the page, re-joins the cards the group had dropped while the app page was
   up (`hb_ui.c:465-474`), and then, at `hb_ui.c:483`, calls `lv_group_focus_obj(first)` - the ring goes to the first
   card. So the release lands on the first card with no rebuild in the path at all, which is why the probe parked on a
   card and holding back still has to be measured rather than reasoned about.
   The rebuild is the other half of the class, and its sites are `hb_ui.c:1715` (the tick, on a crashed app or a denied
   permission, when the launcher is the current page), `hb_ui_rebuild_home()` (a page turn, `hb_ui.c:1722`) and
   `hb_ui.c:1797`. Each destroys cards that the device may be holding, and each is a place the press has to be cancelled.
3. The release arrives at an input device whose pressed object no longer exists. LVGL resolves it against the object now
   under the pointer, or against the new tile that took the old one's place. The launcher that replaced the launcher
   receives a release for a press it never saw, and acts on it: the first tile opens.

Hold is only how this was found. Hold is the one input that keeps a press down across a rebuild, so it is the input that
makes the window wide enough to see. A tap has the same window and it is shorter.

## Why the fix is not in the launcher

A guard in the launcher - "do not rebuild while pressed" - covers the launcher and leaves every other page that rebuilds
in a press's dispatch with the same hole, and the next page to grow a rebuild will not know this exists. The rule belongs
where the destruction happens, once, so a page cannot forget it.

## The rule

**A rebuild that destroys widgets must first cancel any press in flight.** Before a page is cleaned or a subtree is
destroyed, the input device's press state is reset, so no release can be delivered to a replacement that never saw the
press. The mechanism is in the vendored LVGL and does not need a patch to it: `lv_indev_reset(lv_indev_t *, lv_obj_t *)`
in `components/lvgl/src/indev/lv_indev.h:230` clears the device's pressed object, and with a NULL object it sends no
release to anything.

The call site is the rebuild path, not each caller: `hb_ui.c:1715` and the two other `hb_screen_home_build` sites
(`hb_ui.c:1726`, `hb_ui.c:1797`) go through one helper that resets the press and then rebuilds, so a fourth site cannot
be written without it.

## The instrument, which comes first

The browser is the only thing that has ever seen this, and a browser is not in the set. The probe must:

- park the ring on a named tile (not the first one) through the harness's own step sequence (`HB_DRIVE_SEQ`, names
  `next`/`prev`/`enter`/`back`);
- send the press, then **pump frames** so the rebuild happens inside the press's dispatch, then send the release;
- read which page is up afterwards, and the ring's position on the launcher.

The middle step is not the gap it first looked like, and this paragraph is the correction: the harness's input stub
already holds a press across polls. `HB_HOLD_PRESS_MS` (`host/render/stubs.c`) keeps a press down for that many
milliseconds of harness time, one poll being 10 ms, and `host/render/hold_proof.sh` already runs the sustained gesture in
four cases through `./render hold` - a 200 ms press does not go back, a 900 ms hold does and changes the frame, the
gesture refuses while the lock is set, and `hb_ui_back()` itself leaves a running app. So a press that outlives a frame is
expressible today, and cases 2 and 3 have instruments already.

What is still missing is the interleaving: the held press has to be on a **launcher tile** while a **rebuild runs inside
the press's own dispatch**, and then the release has to be read for which page is up. `HB_DRIVE_TEARDOWN` is the closest
existing shape - it registers a teardown callback so the page dies inside the press's dispatch - but nothing yet holds a
press on a tile across a `hb_screen_home_build()` and then reads the page that the release landed on. That is the piece
the probe needs, and it is smaller than a new input mode.

**Failure direction, on the unfixed tree:** ring parked on BLE Lab, press Back, pump, release - the page that is up is
Wi-Fi Lab. **After the fix:** the launcher is up, the ring is where the launcher put it, and no app started.

The probe is written and proved red on the current tree before the fix lands. A fix whose instrument was written after it
is a fix nobody can say was needed.

## The three cases the probe must carry

A rule that cancels presses in flight can over-cancel, so one case is not a probe. All three go through the same missing
capability - a key held down across pumped frames - and differ only in what happens while it is down.

1. **The defect.** Ring parked on BLE Lab, press Back, pump so the rebuild happens in the press's dispatch, release. On
   the unfixed tree Wi-Fi Lab is up, which is the first tile. After the fix the launcher is up and no app started.
2. **The ordinary press.** A tap on a tile still opens that tile. A fix that silences the press it was meant to protect
   has moved the row rather than closed it, and this is the case that says so.
3. **The legitimate long press.** A hold that does not trigger a rebuild still completes. The tree has this gesture:
   `components/qareen/src/ui/hb_hold.h` times it from the raw pressed state, `HB_HOLD_MS` is 800 ms, and the reader in
   `hb_input_indev.c` drives it with `hb_hold_step()` plus the arc on the top layer. `hb_hold_step()` is a pure function
   of `(pressed, now_ms, owned_elsewhere)`, so the gesture is already measurable without a panel: the suite side of case 3
   is a suite over that function. What is *not* yet expressible is the same gesture through the frame probe, because the
   probe cannot hold a key across frames - the same gap as cases 1 and 2. If that capability lands, all three are
   frame-level cases; if it does not, case 3 is a suite over `hb_hold_step()` and a frame case only for the arc, and that
   limit is stated rather than assumed.

## What the probe has established, and the limit it hit

The park works: `./render holdclass` with `HB_PARK=1` on t-embed focuses the launcher's first card and moves the ring one
step, and the trace shows the ring arriving at the first card at about 640 ms **while the press is still down** - which is
the launcher's focus move under a press, seen from the harness.

The case still does not reproduce: with a hold of 900, 1500 and 3000 ms the page afterwards is still the launcher and no app
opens. So on this harness the release does not land on the first card.

The trace cannot yet say **why**, and the reason is an instrument limit rather than a result: the only press-state accessor
the harness exposes is `hb_input_indev_last_enc_state()`, and it is a latch - it is set when a press arrives and never
cleared - so the trace's `press=` column reads 1 for the whole run whatever the stub did. Until the probe can read the
indev's live state (or the stub's own press counter) per poll, the two candidates cannot be told apart:

- LVGL's own object deletion already cancels the press in the harness path, in which case the module's cadence is what has
  to be reproduced; or
- the harness's poll cadence lets the release arrive before the focus move is processed, which is the ordering problem this
  row hit once before.

This is the second time this row has hidden behind exactly this gap, so it is written down rather than worked around: **the
harness cannot currently reproduce a defect the glass shows**, and that limitation is part of the row until a probe reads
the press state poll by poll.

### The release cannot be dated yet, and the reason is the stub's own hold

With a live state accessor (`hb_input_indev_last_state()`, host builds only, reporting the state of the most recent read
rather than latching on a press) the trace reads PRESSED on every poll from 10 ms to 2810 ms with `HB_HOLD_PRESS_MS=900`,
and to 5 s of frames in a longer loop. So under this probe's own pump the stub's sustained press never ends, which means
the press the case is about is not being released at all inside the run: the release that lands on the first card on the
glass has no counterpart here.

That is a third candidate, and it is the one the evidence now points at, ahead of the two above: the stub's hold counter
counts polls and the probe pumps frames, and the two clocks do not meet where the doc assumed they did. The next step is
to find the poll the stub is counting on (whether the indev read runs once per pumped frame or on its own period) and make
the probe hold the press for a stated number of reads rather than a number of milliseconds, so the release happens where
the probe can see it.

### It reproduces, and the earlier silence was the loop ending too early

`./render holdclass` now reproduces the defect on the current tree, on two boards:

    HB_BOARD=t-embed HB_PARK=1 HB_HOLD_PRESS_MS=900 ./render holdclass
    holdclass|board=t-embed|members=4|park=1|parked='not the first card'|before=''
    holdclass|after='wifi'|indev=encoder|reads=130
    holdclass|DEFECT: 'wifi' opened from a press on a card that was not the first

and the same line on t-display-s3. It exits 1, so it can be a gate line rather than a printout.

The stub's hold counts **reads**, not milliseconds, and the indev reads about every 30 ms of pumped frames, so a
`HB_HOLD_PRESS_MS=900` hold is 90 reads - about 3.4 s of frames. Every earlier run of this probe stopped between 1.4 and
2.8 s, before the release existed, so the empty page it printed was the loop's end and not the tree's behaviour. The read
counter is what settled it: `reads=21` when the ring moved at 640 ms, `reads=91` when the press ended at 3440 ms.

So the answer to "which is it" is neither of the two candidates that were open: LVGL does not cancel the press in this path,
and the cadence was not the problem - the probe simply had not run long enough to see a release. The limitation written
above stands corrected in the same place it was written, because a limit that turns out to be a loop bound must not stay in
the record as a property of the harness.

## The fix, and the three cases on a clean tree

The rule in its wider form: **when the object under a press changes - destroyed, replaced, or the ring moved to a
different object - the press is cancelled.** Two halves, both needed, both landed:

- `hb_input_indev_cancel_press()`: clears the toolkit's pressed object **and** calls `lv_indev_wait_release()` on the
  device that was being processed, so it takes no further input until the physical key comes up. That second call is the
  one that stops a RELEASED/CLICKED pair reaching an object that never saw a PRESSED - the census on the first card
  showed `released=1 clicked=1 pressed=0`, which is exactly that pair.
- Called from the focus move in `hb_ui_show_home()` (only when the ring is moving to a different object) and from both
  rebuild sites, `hb_ui_rebuild_home()` and the crash/permission tick.

Three earlier attempts were ruled out by the poll trace, not by argument: `lv_indev_reset()` alone; that plus
`lv_indev_stop_processing()` for the cycle; and spending the press in the reader for the read the gesture fired in. Each
left the pair arriving.

Verified on a clean tree at `840d695d`+:

| case | instrument | result |
| --- | --- | --- |
| the defect | `HB_PARK=1 HB_HOLD_PRESS_MS=900 ./render holdclass` | exit 0 on t-embed, t-display-s3 and t-embed-cc1101, `after=''`; the first card receives `focused=1 pressed=0 released=0 clicked=0`. Before the fix the same command exited 1 with `DEFECT: 'wifi' opened from a press on a card that was not the first` |
| the ordinary press | `HB_HOLD_PRESS_MS=100 ./render presspath` | `clicks=1 opens=1 page='wifi'` - the card the ring was on, with PRESSED, RELEASED and CLICKED all delivered to it |
| the legitimate hold | `host/render/hold_proof.sh` | 4 cases pass: a short press holds, a 900 ms hold goes back, the lock holds both ways |

The keypad boards are not this case: the hold gesture is the encoder's press and nothing else, so on t-deck and cardputer
`HB_HOLD_PRESS_MS` is a KEY press on the focused card and the card opening is the correct behaviour. The probe says so on
those boards instead of failing them.
