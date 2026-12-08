
## The capture format (QCAP, version 1)

One format for everything the device captures, because every capture feature
writes here and one reader has to be able to open all of it. Little-endian
throughout. `n` is the name length and `p` the payload length.

| offset | size | field |
| --- | --- | --- |
| 0 | 4 | magic, the ASCII bytes `QCAP` |
| 4 | 1 | version, currently 1 |
| 5 | 1 | kind: 1 sub-GHz, 2 infrared, 3 iButton, 4 NFC |
| 6 | 1 | flags, reserved and must be 0 |
| 7 | 1 | name length `n`, 1 to 32 |
| 8 | `n` | name, UTF-8, no terminator |
| 8+n | 4 | frequency in Hz, 0 when the kind has no carrier |
| 12+n | 2 | bit count |
| 14+n | 2 | protocol id from our own table, 0 when the kind has none |
| 16+n | 4 | payload length `p`, 1 to 4096 |
| 20+n | `p` | payload bytes |
| 20+n+p | 32 | SHA-256 over every byte before it |

The decoder is strict, and the strictness is the point: exact length, so a file
with trailing bytes is refused; a version it does not know is refused rather than
guessed at; a length outside the range is refused; and the trailing hash is
recomputed, so a capture edited after it was written is refused with a different
error than one that was never ours.

Kind decides what the middle fields mean, and no field is optional: a sub-GHz
capture carries its frequency and bit count, an iButton capture carries its ROM
in the payload and leaves the frequency at zero, and a reader that needs a field
the kind does not define gets a zero rather than a missing value.

Files live at `<root>/captures/<kind>/<name>.qcap`. The name is a file name, not
a path: separators, a leading dot and anything outside letters, digits, dash,
underscore, dot and space are refused before a path is built, so a capture name
cannot write outside its directory.

## Names on the card

The card is FAT, and the names are evidence, so they are written at full length:
`cases/<case>/captures/<stem>-<first 16 hex of the digest>.json` for an artifact,
`captures/<kind>/<name>.qcap` for a capture, `chain.json` for the chain's high-water state. The
digest in the name is what makes an artifact's name a fact about its bytes rather than a claim about
the order it was written in (Q142, Q184), and it is 16 characters before the extension.

That is longer than 8.3, so the firmware enables long file names (`CONFIG_FATFS_LFN_HEAP=y`). The
build used to have `CONFIG_FATFS_LFN_NONE=y`, which meant FatFs stored the same files as `AUTHZ-~1.JSO`
and `CHAIN.JSO`: names that are not the names the code asked for, that collide when two artifacts
differ only after the eighth character, and that no reader of this document could map back to a
record. `host/tests/check_names.py` reads the names out of the writer and the policy out of
`sdkconfig`, and fails when a name the code produces cannot be stored as written.

A card written by an earlier build keeps the truncated names it has. The device will not see those
files as the case it recorded - it will find no `chain.json` beside them - so such a card is read with
a workstation, not with this firmware. No device has shipped, so there is no card in the field; if one
ever exists, moving it forward is a migration with its own step, not a side effect of this setting.
