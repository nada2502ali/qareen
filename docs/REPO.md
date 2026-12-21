# Repository, licences, keys and recovery

## Licence position of the reference firmware

Verified from each repository's own LICENSE file on 2026-12-07, not from memory.

| Project | Licence | Copyleft | If we copy code | If we reimplement the behaviour |
| --- | --- | --- | --- | --- |
| pr3y/Bruce | AGPL-3.0 | Strong, and network use counts as distribution | The combined firmware becomes AGPL-3.0. We would have to publish the complete corresponding source of our firmware under AGPL, and offer it to anyone who interacts with it over a network. A private repo plus a distributed binary is not compliant. | No obligation. Behaviour, a menu layout, a protocol or a feature idea is not copyrightable expression; our own implementation stays ours. |
| justcallmekoko/ESP32Marauder | MIT | No | Allowed. Keep the copyright notice and permission text in NOTICE. | No obligation, but we credit it anyway. |
| Spooks4576/Ghost_ESP | MIT | No | Allowed, same NOTICE condition. | No obligation; we credit it. |
| flipperdevices/flipperzero-firmware | GPL-3.0 | Strong | The derivative work must be GPL-3.0 and its source offered to anyone we distribute to. Private repo plus distributed binaries is not compliant. | No obligation. |

Consequence, and this is the answer to "can we take any model from them because we
are combining them": no. Bruce and the Flipper firmware are strong copyleft, and
shipping a device that contains their code obliges us to publish our own source
under the same licence. The only path that keeps this repository private and
ours is to read them, understand the behaviour, and write our own code. The two
MIT projects could be copied with attribution, but mixing copied MIT files into a
codebase whose whole point is that it is our own work buys nothing, so we
reimplement there too and credit them in NOTICE. This is what DECISIONS D62
records, and it is a rule, not a preference: no source file from Bruce, Marauder,
Ghost ESP or the Flipper firmware is pasted into this tree.

## Where the pin maps came from

Every board profile in `main/hal/hb_board_profile.c` names its source; the same
list here so a pin can be re-checked without reading the code.

- LilyGo T-Embed CC1101: `wiki.lilygo.cc/products/t-embed-series/t-embed-cc1101`
  and the `Xinyuan-LilyGO/T-Embed-CC1101` README pin block. Display ST7789
  170x320, BL 21, CS 41, DC 16, SCLK 11, MOSI 9, no reset pin; CC1101 CS 12,
  GDO0 3, SW0 48, SW1 47; PN532 at 0x24 on SDA 8 / SCL 18.

  The two radio numbers were wrong in this file until 2026-12-21: it said the
  radio was on CS 44 and GDO0 43, which are the board's nRF24 chip select and
  chip enable. The vendor's examples/utilities.h gives BOARD_LORA_CS 12 and
  BOARD_LORA_IO0 3, the
  board manifest has carried 12 and 3 since 2026-12-11 with that evidence written
  beside them, and this file was the last place still saying otherwise.
- LilyGo T-Deck: `wiki.lilygo.cc/products/t-deck-series/t-deck`, "Pin Mapping".
  TFT CS 12, DC 11, BL 42, SPI 40/41/38, SD CS 39, SX1262 CS 9, BUSY 13, RST 17,
  DIO1 45, keyboard INT 46, trackball 3/2/15/1, power enable 10.
- LilyGo T-Display S3: `wiki.lilygo.cc/products/t-display-series/t-display-s3`
  pin table. 8-bit parallel: BL 38, power EN 15, RST 5, CS 6, DC 7, WR 8, RD 9,
  D0-D7 = 39, 40, 41, 42, 45, 46, 47, 48.
- M5Stack Cardputer: `docs.m5stack.com/en/core/Cardputer`, PinMap. ST7789V2
  BL 38, RST 33, DC 34, MOSI 35, SCK 36, CS 37; SD 12/14/40/39; keyboard 74HC138
  Y7-Y0 = 7, 6, 5, 4, 3, 15, 13 and A2-A0 = 11, 9, 8; speaker I2S 41/42/43; IR 44.

## A document that looks right is not evidence

The pin maps above were re-checked on 2026-12-21 by opening the vendor's own page for each board. That pass found a
trap worth writing down, because the next person will hit it too: two M5Stack boards carry almost the same name.
`docs.m5stack.com/en/core/Cardputer` is the Cardputer - ST7789V2, 240x135, display pins G38 G33 G34 G35 G36 G37.
`docs.m5stack.com/en/core/Cardputer-Adv` is a different board with a different display row (G8 G9 G41 G46 G43 G42). Both
pages are laid out identically, both are titled as a Cardputer, and both carry a table that reads as authoritative.

What caught it was not the page and not the prose: it was that the second source disagreed. The manifest had the
Cardputer's row from the Cardputer page; the Advanced page's row did not match it. A document that looks right cannot
be told from one that is right by reading it. The only way to tell is a second source that disagrees, and when two
sources disagree the disagreement is the finding to report, not a discrepancy to smooth over by picking the tidier one.

The same rule decides what a table does with a field it cannot source. `panel_controller` and `psram_mb` are absent
from the board manifest for every board whose vendor page does not state them, and `docs/BOARD-TABLE.md` prints that
absence as a word rather than a blank. An absent field is a fact the table states; a plausible number with no citation
behind it is not a field, and the next reader has no way to tell the two apart once the citation is missing.

## Deploy key

Status: not created yet. The approved route is a repository-scoped SSH deploy
key with write access to this one private repository, never an account token.
When it exists this section carries the public key fingerprint, the exact
`~/.ssh/config` entry, the repository-side path (Settings, Deploy keys, Allow
write access) and the removal steps, so the key can be revoked without guessing.

## Burn procedure: do not run until the first production board exists

Written down so it is reviewable now and executed never, by accident, on a
development board.

1. Confirm the signing key is the production RSA-3072 key, held offline, used
   with PSS, SHA-256, MGF1 and a 32-byte salt.
2. Confirm the DS key blob partition is populated and reads back, because the
   DS private key parameters live in flash, not in eFuse, and a device without
   the blob cannot sign evidence.
3. Burn the Secure Boot digest first, then the XTS keys, then the DS HMAC key.
   That order matters: after Secure Boot, eFuses can no longer be read-protected
   by default, so anything that must be protected is protected before the burn.
4. Set the secure-version floor deliberately. It is a 16-step lifetime budget.
5. Record the public halves and fingerprints in the provisioning database, then
   verify the readback.

Two consequences nobody should discover in the field: turning on Secure Boot or
flash encryption kills the ROM USB-OTG DFU path, so recovery is UART or nothing;
and a partition table used with anti-rollback may not contain factory or test
subtypes, so "erase otadata and fall back to factory" is not a recovery path.

## Reference set

What the design rests on, per area, from file 16. Read the source of record before
changing anything in the matching area.

- Update chain and signing: ESP-IDF Secure Boot v2 and OTA documentation for this
  IDF version, esp_ds API reference, and the anti-rollback section of the
  partition table docs.
- Evidence and hashing: RFC 8949 (CBOR), RFC 3161 (timestamping), FIPS 180-4.
- Radio behaviour and limits: the ESP32-S3 datasheet and TRM radio chapters, the
  CC1101 and SX1262 datasheets, PN532 user manual.
- Panels and boards: each vendor's own wiki or schematic, as listed above.
- Firmware practice: the four reference firmwares read as behaviour, never copied
  (D62), plus their issue trackers, which is where the failure modes in
  docs/FAILURE-CHECKLIST.md come from.

## What the instruments have in common

Seven defects this week were one shape: a checker measuring something other than what it claimed to
measure. The register header was compared against itself, so a manifest naming a commit nobody could
fetch passed. The frame diff wrote its own baseline before comparing, so every frame matched. The
access point was classified as a passive receive, so the radio gate's rule was applied to the wrong
act. And the cut-label rule counted labels on pages nobody had opened, so a scrolled settings frame
failed on rows that were not on it.

The fifth is the cleanest, because the geometry made the answer unreachable rather than the code being
careless: the record's reach answer asked only whether a label's bottom edge was cut, and for a label
scrolled above the window the visible box is the intersection of the clip with the label's own box, so
its bottom edge equals the label's bottom edge by construction. The question could not be answered for
that case at all. Five boards reported 52, 48, 42, 42 and 42 cut labels with reach "none" on one frame;
after the answer asked both edges, every one of them reads "scroll" and the frame has zero violations,
with the rule unchanged - HB_REACH=none still fails the same frame by row name.

The sixth is the sharpest, because it produced a right answer nobody had asked for. A record whose body named a
different artifact verified clean; the compare that refuses it was added, and the case that forges such a record was
written afterwards. Against the file without the compare the case went red, but the verifier had refused the record
anyway - "the chain does not recompute" - which is a rejection. A case that asserted only "the verifier refuses it"
would have been green on the broken file and green on the fixed one, and the defect would have stayed invisible behind
the right outcome. So the case asserts the reason, not the refusal: `HB_ERR_IMAGE_HASH` and the sentence "does not
match the digest its own record names", where the old file answers `HB_ERR_CHAIN_BROKEN`. Asserting the reason is what
turned a refusal that was already happening into evidence that the compare is doing it.

The seventh is the one every reader misread, and it is why the frame baseline is now a check that cannot write. The
sweep's last step compared each frame with `frames.sha256` and then wrote the current digests over that file in the same
pass, so a changed frame was printed once and became the truth. "520 frames, 0 failed" therefore meant "520 frames were
readable and every other check passed", and said nothing at all about whether a frame had changed - while everyone read
it as the visual regression guard. It now means both: `frame_manifest.py` compares and exits non-zero on any change and
has no flag that writes, `make frames-accept` is the only thing that moves the baseline and prints every frame it
accepted with the digest it had and the digest it now has, and CI runs the comparing form, so a pull request that
changes pixels carries the re-recorded manifest in its own diff. The rule that came out of it is general: a check that
writes is not a check.

None of these was a bug in the code under test. Each was an instrument that answered a question
adjacent to the one it was asked, and a green from it meant nothing. So: when a check passes, the
first question is what it actually read - the same file it wrote, the same value twice, a class
nobody chose, a population nobody counted. When a check fails, the first question is whether the
failure is on the thing the check names. An instrument that cannot fail, or cannot tell two cases
apart, is not an instrument, and the fix belongs in the instrument - never in the rule's width.
