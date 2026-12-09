# Q537: the bar rule ran on one page

**The row.** `hb_app_bar_check()` is called from exactly one place, `app_mission.c:411`, while twelve app files build
bars with `hb_app_bar`. `main_render.c` refuses a frame where `hb_app_bar_overflow()` is not zero, so the refusal
existed and almost nothing ever asked it. A bar too wide for its panel wrapped instead of hanging off, and the sweep
rendered the wrapped page as a pass.

## What was measured, before any fix

The check was wired into the eleven pages that did not call it, the host build was rebuilt, and every app was rendered
on every board with a panel size. Five pages broke the rule their own page already carried:

| board (panel) | page | how much wider than the bar |
| --- | --- | --- |
| t-display-s3, t-embed, t-embed-cc1101 (170 px) | terminal | 113 px |
| t-display-s3, t-embed, t-embed-cc1101 (170 px) | logs | 38 px |
| t-display-s3, t-embed, t-embed-cc1101 (170 px) | settings | 34 px |
| cardputer (240 px) | terminal | 17 px |

t-deck (320 px) was the only board where every page fitted, which is why the page that broke the rule most looked
fine in the frames that were rendered by hand.

## The fix, and why it is not one change

- **The wiring.** `hb_app_bar_check(bar)` after the bar's last button and its layout pass, in all twelve pages. This
  is the row's own instruction and it is what makes the rest of the numbers visible at all.
- **logs and settings** keep both actions and move to `hb_button_sm`, the micro variant the mission and terminal bars
  already use where the words have to fit a narrow panel. Two f_sm buttons were 38 px and 34 px over; in the micro
  face they fit, and settings keeps the short word on a narrow panel because the full one is still 17 px over there.
- **terminal** loses the chip bar. Seven chips are 113 px over on a 170 px panel, so no arrangement of them is a bar:
  the chips are a convenience and the input line is the app (Q460 closed). The bar keeps one chip, COMMANDS, which runs the
  `help` command through the same dispatcher a typed command uses, so all seven names are one tap away and nothing is
  dropped silently. D135.

## The gate

The sweep renders every app on every board and does fail on a refused frame, but the sweep is not in the set a push
runs, so the rule was still checked only when somebody remembered. `host/render/check_bars.sh` is the rule as a gate:
every app in the renderer's own table, on every board whose manifest declares a panel size, through the same path.
It prints `80 pages on 6 boards, 0 refused, 1 skipped: safe-s3` - the count carries its denominator and its skip, and
a renderer that cannot list its apps is a failure with its own sentence rather than a pass over nothing.

Proven in both directions: with the check wired and the pages unchanged the gate exits 1 with the five failures above;
with the pages fixed it exits 0 over the same 80 pages.

## What this row surfaced and did not fix

`check_scrollbar` now fails `app-settings` on the three 170x320 boards: the card at [20,159,147,194] records `sb = -2`
(its content is two pixels shorter than its box) and the frame draws a 35-row bar down its right edge at x = 148.
That card only reaches the height the checker judges (two rows) because the bar above it got shorter, so the bar was
there before this row and nothing could see it. It is reported, not papered over: the record and the picture disagree
about whether that card scrolls, and the fix is in whichever of the two is wrong, not in the height of the bar.
