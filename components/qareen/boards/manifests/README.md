# Board manifests

Status: the source of truth.

These files are the board table. `tools/boardgen.py` reads them and emits
`components/qareen/boards/hb_manifest_gen.c`, which `hb_board_profile.c`
includes; the hand-written structs are gone. Adding a board is a file here and one
run of the generator.

The swap was checked field for field against the table it replaced: six boards,
every field, zero mismatches, and the device build compiles the generated table.
Note what that check does not cover: the host render harness has its own board
table, so the frames it draws do not exercise this one. The frames are unchanged
because nothing they read moved, not because the swap was proven through them.

Two things this extraction already shows:

- Six boards have a profile: t-embed-cc1101, t-deck, t-display-s3, cardputer,
  t-embed, safe-s3.
- `t-watch-s3` does not. It appears in `hb_caps.c` as a capability row with a
  240x240 panel and a battery, and the render harness draws frames at that size,
  but there is no pin map for it anywhere in the tree. The T-Watch S3 frames are
  layout evidence for a 240x240 panel; they are not evidence that a T-Watch S3
  profile exists. Decision D97: it is off the supported set, and it stays in the
  harness as a size. The supported set is the boards that have a manifest and an
  input the firmware drives: t-deck, cardputer, t-embed, t-embed-cc1101.
  `t-display-s3` has a manifest and declares `HB_INPUT_SERIAL`, and `safe-s3` declares
  `HB_INPUT_NONE`: a serial console and a fallback profile, neither of them a control
  surface, so neither is a user-facing target.

## The keyboard pin maps are missing

`cardputer` and `t-deck` both declare `HB_DEV_KEYBOARD`, and neither manifest has a
single pin for it: no rows, no columns, no interrupt line, no controller address.
That is why `hb_hal_input.c` drives an encoder or a trackball and says a keyboard
needs its own driver. Writing that driver without the pins would be inventing them,
which is what D97 refuses for t-watch-s3. The pins have to come from the same
documents the rest of each manifest cites (M5Stack's Cardputer pin map, LilyGo's
T-Deck pin table), read and recorded here before the driver exists.

The five capability families (CC1101 sub-GHz, NRF24, NFC, IR, GPS) get declared
here as a bus plus a device, per docs/BOARD-PROFILES.md. CC1101, PN532 and IR are
already in the device bitmask of the T-Embed CC1101; NRF24 and GPS have no entry
anywhere yet.

### Keyboard fields

`kb_sel` lists the decoder select lines in bit order, lowest bit first (A0, A1, A2 for a
74HC138), so a driver writes row index `i` bit by bit down the list. `kb_in` lists the
read-back lines in the order the column chart pairs them, which for the Cardputer is the
documentation's Y7 first, down to Y0. Both are per-board facts, not driver constants: a
board with a different decoder changes the manifest, not the code.
