# Screen 24 - Lock - rebuild plan

Source of truth: the sheet, `docs/DESIGN/sheet/src/screens.ts` entry `n: 24`, read from the
branch tree. Measured against the page by `host/tools/sheet/compare.py` at ui/sheet-launcher
4ea33c0b: 12 strings missing, 5 extra, both boards, no moved pair.

## What the sheet draws

- crumb `QAREEN > LOCK`, title `ENTER PIN`, no back word (this screen has no way back, which is
  the point of it), scope cell `LOCKED` unlit, clock and battery as usual.
- body `keypad`: four dots, two filled (`filled: 2, of: 4`), a 3x4 grid
  `1 2 3 / 4 5 6 / 7 8 9 / CLR 0 OK`, the focused key in the accent (`focus: 4`), the body note
  `TURN A DIGIT - PRESS TO SET`, then `5 OF 5 TRIES LEFT` and `AT 0 THE CONSOLE LOCKS 30 S`.
- foot: `HOLD OFF` dim, `PRESS SET`, `TURN DIGIT`.

The sheet's own note on the entry says the tries line belongs to the lock, not to the mistake,
because a rule a user only meets after failing is a rule they meet too late. So the tries line
and the lockout rule are drawn on the entry screen, not only after a wrong PIN.

## What the page draws today

`components/qareen/src/ui/screen_lock.c` (326 lines) draws four bordered digit boxes with the
focused one in cyan, the digits in the boxes themselves, `TURN, PRESS TO MOVE` under them, and
`PIN locks this screen, not the flash`. No crumb, no title, no keypad, no tries line, no footer
cells, no scope cell. Input is turn = change the digit under the cursor, press = move and submit
from the last box; both spellings of the turn key are accepted, and the reasoning for that is in
the file and stays true after the rebuild.

## The rebuild

1. Header: use the same `head_build` the launcher and app pages use, crumb `QAREEN > LOCK`,
   section `ENTER PIN`, no back cell. The scope cell comes from the shared header, not from this
   file, so nothing new is invented here.
2. Body: four dots replace the four digit boxes - filled count = digits already set. The digits
   themselves stop being drawn as characters: the sheet draws dots, and a PIN on the glass is a
   PIN someone reads over a shoulder. This is a change in what the screen says, so it goes in the
   report rather than being slipped in.
3. Keypad: 3x4 grid of twelve keys, focused key painted in the accent. The keypad is a drawing of
   the knob's state, not twelve touch targets: on t-embed the only input is the knob, and the
   existing `handle_key` keeps its semantics (turn changes the digit under the cursor, press
   moves to the next box and submits from the last). The grid's focus follows the same cursor.
4. Tries line and lockout line under the pad, from `hb_lock_tries_left()` and the lockout rule in
   `hb_lock_wait_s()`. Both already exist; neither is drawn on the entry screen today.
5. Footer: three cells, `HOLD OFF` dim (HOLD does nothing on this screen and the cell says so),
   `PRESS SET`, `TURN DIGIT`. Same footer builder as every other screen.
6. Keep: the edit-mode leak fix in `pad_delete_cb`, the ENTER-is-not-submit reasoning, the
   set-mode confirm flow, and every string the wrong-PIN and lockout paths draw.

## Checks before it counts

- `make -s render && make -s sweep` on the branch tree, then `compare.py` for screen 24 alone:
  the target is 0 missing / 0 extra on t-embed and the only t-display-s3 difference left being
  the family column the sheet still has to fix.
- The pad still sets and enters a PIN under the harness: the set flow, the wrong-PIN path and the
  lockout path each still draw their strings.
- Every string is ASCII (the sheet takes ASCII; the faces carry no U+203A and no U+00B7).
- Frame looked at, not just counted: the dots, the focused key and the footer read at 170x320.

## Not in this rebuild

The lock is not a secret-keeping screen and this plan does not claim it is: the PIN is held only
long enough to hash it, as the file already says.
