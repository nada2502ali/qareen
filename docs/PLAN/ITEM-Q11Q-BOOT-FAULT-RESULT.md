# ITEM 11q: the boot fault's result code has no reader

## What the code says
`hb_boot_fault_result()` returns the `hb_result_t` of whatever went wrong at boot, or `HB_OK` when
nothing did. It has no caller. What the product does show is the headline string
(`hb_boot_fault_headline_get()` on the boot screen) and the long note (in the log, through
`hb_boot_fault_note()`).

So the operator sees a sentence and the log carries a paragraph, and the one thing that can be
compared with a bug report or a manual - the result code - is reachable by nothing.

## Candidate surfaces
- **Console `info`** already prints a `boot` line from `hb_boot_trust_state()`. A `fault` line there
  when the result is not `HB_OK` is the smallest caller, and the console is where someone goes to
  report a fault.
- **Boot screen.** Q393 measured the headline to fit a 158 px row on the 170 px boards. Adding a code
  to that line risks the overflow the measurement exists to prevent, so if the code goes on the glass
  it needs its own row and its own frame.

## What blocks it today
The suite has no harness that runs a console command and captures its output: `test_bootfault.c`
covers the notes and the headline, and nothing calls into `hb_console.c`. Wiring the `info` line
without that harness means the line ships unasserted, which is the "path that exists and nobody can
walk" defect one step later.

## Order of work
1. A console test harness that runs a command and captures stdout (also needed by every future
   console row, including 11p's `trust replace`).
2. The `fault` line in `info()`, asserted through it.
3. Only then consider the glass, with a frame.
