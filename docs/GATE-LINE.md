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

## What this line does not say

It does not say the tree is green. It says which gates were read, what each answered, and which were
not read - and the eight are named so that the next reader does not have to guess whether the number
was the set or a part of it. A partial reading that names itself is worth more than a whole reading
that cannot be produced.
