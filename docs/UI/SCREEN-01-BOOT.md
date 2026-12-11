# Screen 1 - Start-up check - rebuild plan

Source of truth: the sheet, `docs/DESIGN/sheet/src/screens.ts` entry `n: 1`, and its own picture
`docs/DESIGN/sheet/01-start-up-check.png`. Measured at ui/sheet-launcher 4765052b: 11 missing, 7 extra on t-embed.

## What the sheet draws

- scope `NO SCOPE` in the strip, crumb `QAREEN > BOOT`, title `STARTING UP`, no back word.
- body `boot`: five steps - SOFTWARE (warn), FILE LIST (ok), SETTINGS (ok), PIN SET (ok), CLOCK (warn) - drawn as a
  tick rail with the word beside each step, then the line `STARTED - 2 OF 5 NOT MEASURED`.
- foot: `HOLD NONE` dim, `PRESS CONTINUE` live, `NONE` dim.

The sheet's own note says this page appears only when a check could not run, and that no screen may say READY over a
line nobody measured: the line under the rail is the state, not a verdict.

## What the page draws today

`screen_boot.c` is a five-stage animation - mark, lockup, identity block, self test, fail band - and its rows are six
hardware probes from `hb_design.h`: DISPLAY, PSRAM, STORAGE, RADIO, NFC PN532, DEVICE KEY. Under `HB_HOST_BUILD`,
`probe_step()` answers STEP_OK only for the panel it is drawing on and STEP_SKIP for every other step, deliberately:
the harness has no PSRAM, no card and no radio and must not print a green claim.

## The five checks and their sources

| check | source | verdict off-device |
| --- | --- | --- |
| SOFTWARE | `hb_boot_trust_state()` | UNMEASURED, always, in this build: both call sites into `hb_boot_trust_eval` pass a NULL running-image digest, so no board can reach VERIFIED (Q553, Q730, Q732) |
| FILE LIST | `hb_hal_storage_mounted()` and the listing under `hb_hal_storage_root()` | OK when mounted, FAIL when not. The harness mounts by default; `HB_NO_STORAGE` turns it off |
| SETTINGS | `hb_config_get_*` | OK when a read returns. The harness answers from the stub store in `stubs.c:103-112` |
| PIN SET | `hb_lock_is_set()` | OK when a PIN is stored, absent otherwise. The harness answers from `s_fake_lock` |
| CLOCK | `hb_time_clock() == HB_CLOCK_SNTP` | OK when the clock came from SNTP, unmeasured otherwise |

Nothing here needs a harness hook: every check has a source that answers off-device. The one that can never answer is
SOFTWARE, and that is a fact about the firmware rather than about the harness.

## The rebuild

1. Replace `hb_boot_steps` with the sheet's five, keeping the table's shape: label, and the second line the page
   already has room for. The bus strings (ST7789 / SPI 40 MHz and the rest) go with the hardware probes they described.
2. `probe_step()` answers from the five sources above and gains a fourth state, WARN, meaning "could not be measured".
   A WARN row draws the accent colour the sheet uses for it, and its word beside the label says UNMEASURED - the colour
   alone is not a sentence.
3. The line under the rail is `STARTED - N OF 5 NOT MEASURED`, counted from the rows that came back WARN.
4. The footer is the sheet's three cells, with the hold and turn cells dim.
5. Keep: the five-stage animation, the fail band and its two sentences per failing step, `stage_apply()`'s stage rules,
   and the rule that stage 5 is a frame only when a probe actually failed. The fail band's own copy needs a sentence for
   each of the new five, which is a copy decision rather than a port.
6. The status strip is not drawn by this page today and the sheet's scope cell is chrome; the strip is excluded from
   scoring, so the page draws no chip for it.

## Checks before it counts

- Sweep on every board, then `compare.py` for screen 1 alone: the target is zero on t-embed, with the t-display-s3
  column carrying only the family differences.
- The stage checks that read this page still pass: the animation stages, the fail band, and the footer's appearance at
  stage 4 only.
- The full scene set stays green - the teardown leak (Q704) was found by exactly this, and a page that leaves state
  behind fails eight scenes that have nothing to do with it.
- Frame looked at, not only counted: the rail, the words beside the steps and the line under them at 170x320 and at
  240x135.
