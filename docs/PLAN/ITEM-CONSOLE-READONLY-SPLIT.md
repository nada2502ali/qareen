# ITEM CONSOLE-READONLY: the shape of the split, before it is built

## Why
A console suite cannot link `hb_console.c`: one command table reaches scope, tokens, permissions, boot
trust, the radio counters, detect, baseline, crypto and the event bus. Stubbing join only moved the
wall one layer down. A console that can only be tested by linking the whole product is a console
nobody keeps tested, and the console is what an operator has when the screen is gone.

## What exists
`run()` is the dispatch, static, a chain of command matches; `hb_console_line()` is the host seam and
calls it. `help()` and `info()` are already separate static functions at the top of the file.

## The scoped split
1. A new translation unit, `hb_console_readonly.c`, holding `help()`, `info()` and a single entry
   `bool hb_console_readonly(const char *cmd)` that returns true when it handled the line.
2. `run()` calls `hb_console_readonly(buf)` first, exactly where the two commands sit in its chain
   today, and falls through to the rest of the table unchanged. Nothing else in `run()` moves.
3. The header declares the one entry; the functions move, they are not copied. The device and the
   suite run the same code, and there is no second implementation to drift.

## What it buys, and what it does not
It buys a suite that links `hb_console_readonly.c` plus what `info()` actually reads: `hb_sys.c`,
`hb_boottrust.c`, `hb_claim.c` and the HAL stubs. It does not put the effectful commands under test,
and it does not shrink their dependencies - they keep everything they have today.

## The evidence that it changed nothing
- Every string in `help()` and `info()` byte-identical before and after; the suite asserts them, and a
  diff of the moved text is the first check.
- The help listing keeps its order, and every command it named before it still names.
- `run()` keeps the same order of matches, so a line that was handled by `info` is still handled by
  `info` and not by something later in the chain.

## What is not known yet
Whether `hb_claim.c` links without the radio HAL: `info()` calls `hb_claim_count_state()`, and the
claim module may pull the counters that made the first attempt fail. If it does, the scoped split has
to either take that dependency with a stub (and say so) or leave the claims line out of `info()`'s
tested surface, which is a behaviour change and not allowed. That is the first thing to measure, and
it decides whether this shape is small enough to build.
