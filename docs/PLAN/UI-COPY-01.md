# UI-COPY-01: what the glass says to the person holding it

Ordered 2026-12-10 ahead of the frame sweep, on the ground that these frames are what the owner shows people: a screen
that prints `OBS NONE / CF NONE` or an `hb_` symbol at somebody costs him something real, and the sweep keeps.

## The governing rule

A user-facing screen names nothing from the source. No function or variable name, no file name, no register number, no
placeholder standing where a value belongs. And a checker enforces it, not a reviewer remembering to look.

## The nine items the outside reviewer named

1. Source identifiers drawn on C31, C17, boot and Wi-Fi Lab.
2. `OBSERVED NONE / CONFIRM NONE` drawn on every screen.
3. `UNPROV` truncated.
4. Body type too small, with no margins.
5. `STORAGE FAIL` with an orange bar and no action offered.
6. The icon rail is unlabelled.
7. `FAT 78%` beside a battery icon on the same panel.
8. Seven refusal screens saying the same thing.
9. The terminal caret that reads as a typo.

## The instrument, and its blind spot

`host/tests/check_ui_copy.py` reads the frame records the renderer writes, after a full sweep. Its honest claim is narrow
and the docstring says so: no RECORDED user-facing text carries a source identifier or a placeholder. A record is not the
glass - earlier the same day a drawn note was missing from a layout and a frame drew a different page than its name said -
so the checker also fails when a record says it drew a note and does not list it, and it fails rather than passes when it
is given no frames at all.

The blocklist is source identifiers (`hb_` names, call shapes, file names with extensions, `Q` numbers) and placeholder
forms (`NONE` where a value belongs, `UNPROV`, `TODO`, `FIXME`, `XXX`, a bare format specifier, angle-bracket stand-ins).
Product words a person reads - Wi-Fi, FAT, SD, BLE, GPS, SSID, AP, MAC - are deliberately not on it: a checker that flags
those gets suppressed by whoever is editing, and a suppressed checker is worse than none.

Today's state is the debt file `host/tests/ui-copy-debt.txt`, one line per (frame, text) with the item it belongs to. The
file only shrinks, and the gate fails on a line that no longer matches as well as on a text that is not on it, so an item
that is fixed cannot quietly stay claimed and a new one cannot quietly appear.

## Order of work

Checker first, then the nine items in the order above, each one removing its debt lines in the same commit that fixes it.
Item 2 is the largest by frame count and the smallest by effort, so it goes first once the checker is in.
