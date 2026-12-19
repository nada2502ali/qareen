# The gate line, 2026-12-19

What the set read at `bcfc707a`, written down rather than left in a message. Every line below is the
gate's own output; the log it came from is the walk's, kept at `/tmp/gates-full2.log` for as long as
that box lives.

## How it was read

One gate per call, heavy gates first, each into that log:

    for g in $(cat /tmp/gateorder.txt); do
      python3 host/tools/gates/run.py --only "$g" --quiet-explain >> /tmp/gates-full2.log 2>&1
    done

Not one `--all` run, because a whole-set run does not finish inside one shell call here and a
detached background run is killed when the call returns. The consequence is stated rather than
hidden: the line below is a set of single-gate readings taken in sequence, not one run of the set.

## The line

- Gates in the set: **129**
- Read: **121**
- Green: **111**
- FAILED: **6**
- QUARANTINED: **2**
- UNRUN: **2**
- Not read: **8**

## The six failures, classified

| gate | state | what it is |
|---|---|---|
| `mission-note` | FAILED | **A product defect, found by this walk.** "both presses named the same record 'observed.txt': a second press must not overwrite the first". The mission page's record stem became a fixed name in item 23, so a second press overwrites the first press's record. Open; the fixer reads the code before either the product or the gate's expectation changes. |
| `callers` | FAILED | Known and named: 5 new of 705 definitions - `hb_bars`, `hb_bars_set`, `hb_log_state_word`, `hb_app_list_more_top`, `hb_app_rows_fit`. In the register's subject already. |
| `silent-return` | FAILED | Known and named: 6 event-target guards with no log and no state change, in `hb_ui.c`, `app_csi.c`, `app_subghz.c` and `app_wifi.c`. |
| `rostate` | FAILED | Known: the checker crashes, `KeyError: 't'`. A checker that crashes is not a measurement, and it is named here rather than counted as a red. |
| `stubs` | FAILED | Ours, from the nine stubs this night added. Fixed in `277e5953`: "170 allowed, 16 permanent", green. |
| `ui-copy` | FAILED | Ours: the file-list exemption named a scene the sheet retired. Fixed in `bcfc707a` - 445 frames, 0 texts - and the plant still fails and names `screen_settings.c` on a settings frame. |

## The two quarantined, by their own statements

- `editing`: "with the reset off terminal reads '0', so the check measures nothing".
- `citations`: "0 unresolved, 13 closed cited as live".

## The two unrun, with their reasons

- `app-scope`: "NOT RUN: /tmp/hb-render-bcfc707a holds no frames - the run that writes it did not run
  for this tree". The gate declined rather than passing on another tree's frames.
- `verdicts`: "no GITHUB_TOKEN in this environment, so no commit's verdict was read - this is not a
  pass, it is a check that could not run".

## The eight not read

`suites`, `protected`, `guard_order`, `readback_proof`, `rollback_boundary`, `state_sentences`,
`negative-controls-a`, `negative-controls-b`.

`suites` was read separately in the same session and is green: "87 of 87 ran, 0 failed, 0 skipped".

## What the audit did not prove, and why

The audit's 23 items were each classified from the commit that carries it, not from a summary. Fifteen have a named case that failed before the fix and passes now; those are rows in the register, and each close names its case. The other eight do not, and the register holds no row for them, because a row counts what a check holds:

- `7`: a format string. The one suite that can drive console lines has the real gate in the way, so the case cannot go red without changing that suite's shape.
- `10`: a deliberate guard. No test distinguishes it, and no case was invented that would pass either way.
- `12`: a hardware premise. The IR page is an LVGL translation unit no host suite links; it was checked as pixels, not measured.
- `13`, `14`, `16`: page states the render harness cannot produce. See below.
- `17`: a comment. No case by nature.
- `23`: a shape, not a failure. The record's name is a stem the writer replaces with a digest.

### The three the harness cannot reach

Items `13` (the BLE page says the scan is over while the scan runs), `14` (leaving Wi-Fi leaves the next page's chrome hidden) and `16` (the Wi-Fi page says FAILED for the rest of the boot) are each a state no page can be drawn in today: `app_ble` and `app_wifi` are LVGL translation units that no host suite links, and the render harness draws one page at a time, so a page that inherits the previous page's hidden flag has no frame. Making the harness able to enter those three states, a scan running while the page says over, a page opened after one that hid the chrome, and a boot with a crash counter set, is what turns three unproven items into measured ones. It needs no hardware.

## What this line does not say

It does not say the tree is green. It says which gates were read, what each answered, and which were
not read - and the eight are named so that the next reader does not have to guess whether the number
was the set or a part of it. A partial reading that names itself is worth more than a whole reading
that cannot be produced.
