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
  profile exists.

The five capability families (CC1101 sub-GHz, NRF24, NFC, IR, GPS) get declared
here as a bus plus a device, per docs/BOARD-PROFILES.md. CC1101, PN532 and IR are
already in the device bitmask of the T-Embed CC1101; NRF24 and GPS have no entry
anywhere yet.
