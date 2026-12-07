# Board manifests

Status: extracted, not yet the source of truth.

These files were produced from the profile table in `hb_board_profile.c`, one
JSON per board, field for field, so that the next step is a mechanical swap: the
generator reads these and emits the table, and the hand-written structs go away.

Until that swap lands, `hb_board_profile.c` is still what the firmware uses.
Editing a JSON here changes nothing on its own, which is why the file says so
rather than pretending.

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
