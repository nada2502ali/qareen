# The card and the Terminal - study, before any code

Written 2026-12-10. This is the first of the four documents the method asks for (study, plan, review, then the
implementation record). It establishes what the tree does today, requirement by requirement, and names what is
missing. Nothing here is a plan yet, and nothing here is a claim about a board: there is no board, so every fact
below is read from the source.

## What exists

**The volume.** `hb_hal_storage.c` mounts through `esp_vfs_fat` and holds one rule that matters more than the rest:
it never formats on a failed mount. `hb_hal_storage_state()` answers ABSENT, MOUNTED, FORMATTED (was blank) or
DAMAGED, and `hb_storage_may_format(bool blank)` is the pure decision - only a blank volume may be formatted (Q88).
The root is `hb_hal_storage_root()`; usage is `hb_hal_storage_usage(&used_kb, &total_kb)`; `hb_hal_storage_alias()`
gives the 8.3 name the driver generated for an entry. That is the whole card surface the rest of the tree sees.

**Sealing.** `hb_seal()` / `hb_seal_open()` are a container with a 48-byte header (magic `HBS1`, version, key id,
nonce, length), AES-256-GCM with a 16-byte tag and a SHA-256 digest field. The key never lives in the container: the
container asks `hb_seal_key.h` for it, uses it for one seal and zeroes it. The device answer is the eFuse HMAC key
(purpose 8), the host answer is a test key that `check_seal_key.py` refuses a device build from reaching, and an
all-zero block is UNPROVISIONED rather than OK, because a key of zeros seals happily and looks like success. The
evidence layer includes the header; the card's data half would be the second caller.

**The Terminal.** `app_terminal.c` has a one-row input line in the micro face, focused and in edit mode when the
page opens (Q460 closed), and a typed command runs through the same dispatcher and permission check as a chip
(`in_ready_cb` -> `run`). The bar keeps one chip, COMMANDS, and the help command lists the rest (Q537).

**Keyboards.** `hb_input_indev.c` creates an LVGL keypad indev when the profile declares a matrix keyboard, an I2C
keyboard MCU, or carries a keyboard beside it (`board_has_keys()`); `hb_hal_input.c` holds the Cardputer matrix scan
and the T-Deck's I2C protocol, including Tab and shift-Tab as focus moves because those keyboards have no arrow keys.
`hb_input_indev_kind()` answers "keypad" or "encoder" for the record, so a check can hold a keyboard board to the
keypad path rather than to whatever the harness created.

**The refusal register.** `hb_gate.h` holds the classes the device will not do (C17-C25 in `hb_claims.h` are the
same set from the user's side), and `hb_gate_eval()` answers REFUSED_REGISTER for them whatever the operator holds.
That is the list the library's filter has to use; there is no second copy of it to keep in step.

## The six requirements, against the tree

| # | requirement | today | missing |
|---|---|---|---|
| 1 | the Terminal takes keyboard input on boards that have a keyboard | a keypad indev exists for keyboard profiles, the input line is focused and in edit mode, and the scan/I2C protocols are implemented | nothing measured: no frame or check shows a keyboard board typing a command and the command running. The wiring is read, not proved |
| 2 | FAT32, 64 GB maximum | the mount is `esp_vfs_fat`, which is FAT; the cap is nowhere | the cap is not stated, not checked, and not recorded. A 128 GB card would mount and the device would have no sentence for why that is outside what it promised |
| 3 | half the card for the filtered tool library, half for data, no file over half the card | nothing | no budget, no check at write time, no refusal when a write would cross the half, no record of that refusal |
| 4 | a card on first insert is read and shown, and only erased behind a yes | the mount already refuses to format a damaged volume, and formats only a blank one | there is no first-insert flow at all: nothing reads and shows a stranger's card, nothing asks, and nothing can erase behind a yes |
| 5 | after initialisation the device marks the card as its own, so a second insert does not ask again | nothing | no marker, no place for it, no read-back that the marker landed - and a marker written and not read back is the shape Q373 closed: a write with no read-back proves nothing |
| 6 | the library is filtered by the refusal list, and a refused entry is recorded as refused with its reason | the refusal register exists and is one owner (`hb_gate_eval`) | no library, no filter over it, and no record of a refused entry carrying the register's own reason |

## The decision this study has to make

**Which half is sealed.** The instruction is that data must be encrypted when the card is removed, and it does not
say the library must be. The call: **the data half is sealed, the library half is plaintext.**

The reason is what the library is for. A tool library that cannot be read or filled from a laptop is not a library -
the whole point is dropping files onto the card from a computer and carrying it to the device. Sealing it would make
every file arrive through the device or not at all, which is a worse product in exchange for a property nobody
asked for.

The cost, and it is real: a plaintext library tells anyone who finds the card what the device is for. The directory
names alone are a description of the product - the classes of tool it holds, in the register's own words. So the
library's names are chosen to be the least informative set that still lets a person find a file, the card carries no
case id, no operator name and no token in the plaintext half, and the sealing limit is stated the same way
everywhere: this protects the data if the card is lost or stolen, not the device.

## Open questions the plan has to answer

1. **Where the marker lives**, and what it says. A file in the plaintext half is readable by anyone, so it cannot
   name the device or the case; a file in the sealed half cannot be read without the key, so a card whose eFuse key
   was re-provisioned looks like a stranger's card. The honest options are a fixed-name marker file with a random
   card id and a seal over it, or a marker in the sealed half plus a plaintext sentinel that only says "this card was
   initialised by a Qareen device". Which one depends on what a second device must do with a card it did not mark.
2. **What "half the card" means on a volume whose free space moves.** A budget stored at initialisation (half of the
   total the mount reported) is stable and checkable; half of the *free* space is neither. The plan should store the
   budget and check every write against it.
3. **What the first-insert flow shows** on a card holding someone's photos: a count, the largest entries, or the tree.
   The instruction is "read, shown" and the risk is a screen that takes minutes on a full 64 GB card.
4. **Whether a refused library entry is refused at copy time or at run time**, or both. The register's refusals are
   about what the device will *do*; a file that is merely present is not an act, so the filter most likely belongs at
   the point the library is shown and run, with the record written then.
5. **The 64 GB cap**: refused at mount with a sentence, or mounted and refused at format? A card larger than the cap
   that already holds a Qareen volume should not stop working because the cap arrived later.
