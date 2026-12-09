# Q407 is the first piece of the arbitration layer

Written before the code, per the process order. Nothing here is implemented yet.

## What is in the tree today

`components/qareen/interfaces/hb_radio.c` holds one arbiter for everything that
needs the radio stack: one owner at a time, the same mode while held, a nested
acquire by the same owner counted so a matching release cannot free a radio still
in use, and every refusal counted and logged with both owners. `hb_hal_capture_*`
owns the single promiscuous bit the same way.

The owner is a string. `hb_hal_radio_acquire("defense", HB_RADIO_MONITOR)` stores
it, and `hb_hal_radio_release("defense")` compares it. That comparison is why a
second release is refused rather than granted, and it is why Q407 was filed as a
medium row: the double release does not free a radio somebody else holds.

## The three things the string cannot do

1. **A name is not a handle.** Any caller that types `"defense"` becomes the
   owner of record. Nothing distinguishes the defense app from a widget that
   spells its name, so "only the holder may release" is a rule about spelling.
   The same is true of capture: `hb_hal_capture_release("defense")` from any file
   in the tree releases the defense capture.
2. **No lease outranks another.** There is no way to take the radio back from a
   feature that is holding it, except to wait for that feature to release. A
   detector that must stop, or a feature that will not let go, has no path to the
   radio.
3. **A lost window is not recorded.** When defense loses the radio, the frames it
   did not see leave no trace. The page counts refusals; it does not say "there
   was a 40 second hole here, and here is why", which is the only form of that
   fact an operator can use later.

## The handle

`hb_lease_t` is returned by acquire and is the only thing release accepts:

    typedef struct {
        uint32_t gen;      // the arbiter's generation when this lease was granted
        uint16_t slot;     // which lease slot granted it
        uint16_t tag;      // a per-grant value, so a stale copy of a lease does not match
    } hb_lease_t;

`hb_hal_radio_acquire(const char *who, hb_radio_mode_t mode, hb_lease_t *out)`.
`hb_hal_radio_release(const hb_lease_t *lease)`. A release whose `gen`, `slot` or
`tag` does not match the live grant is refused, counted as a forgery attempt and
logged with the caller's name and the real owner's name. The owner string stays,
for display and for logs only; no decision reads it.

The consequence for Q407 is the reason it is the first piece: the double release
stays refused, but now it is refused because the lease is spent, not because a
string did not match. A second copy of the same lease is refused too, which the
string could never do.

## The kill switch

`hb_hal_radio_kill(const char *reason)` bumps the generation, invalidates every
outstanding lease, drops the mode to IDLE, and refuses every acquire until
`hb_hal_radio_rearm()` is called from the console with a reason. It outranks every
lease by construction: a lease carries the generation it was granted under, so
after a kill every lease in the tree is stale at once.

The switch is not a TX feature and does not need one. It is what a detector uses
to stop counting, what a stuck feature is cleared with, and what the console
already needs when a page is left holding the radio.

## The blind window

The arbiter keeps a small ring of intervals: `start`, `end` (0 while open),
`holder`, `mode`, `reason`. A window opens when a receive-only holder loses the
radio (a kill, or a lease granted to a transmit mode), and closes when the radio
comes back to a receive holder. An interval still open at boot is closed by the
boot path at boot time with the duration marked unknown, because the device was
not running to see the end.

The window is read in two places and no others: the defense page, next to the PMF
caveat it belongs with, and the event log. It is not a claim and does not enter
the evidence chain as one; it is the record of a gap, and a gap that is not
written down becomes a quiet network on somebody's screen.

## What this commit will not do

- It will not add a transmit module, a TX lease holder, or a test of one. Phase 0
  is blocked on the owner's C01 decision.
- It will not change the `hb_hal_wifi_*` ownership rules beyond passing the lease
  through. The `owner_holds()` helper in the same file becomes a lease check.
- It will not touch the capture arbiter's ownership model beyond the same handle,
  unless the tests show the two arbiters sharing state they should not.

## Tests that name what they prove

`host/tests/test_arbiter.c`, new:

- a lease releases once, and the second release with the same value is refused
- a lease forged by copying the struct and changing `tag` is refused
- a caller that types the holder's name cannot release the lease
- kill invalidates a live lease, and the holder's release afterwards is refused
  as stale rather than freeing a radio that is already free
- kill outranks a lease granted after it: acquire is refused until rearm
- a blind window opens on kill and closes on the next receive lease, with the
  holder and the reason recorded
- a window left open at boot is closed at boot with an unknown duration

Each case names the claim id it backs (`caps: C29` for the defense rows), because
a capability marked BUILT without a test that names it now fails `check_caps.py`.

## Order

1. Q407 handle plus kill switch plus the window ring, with `test_arbiter.c`.
2. Q401 closed on top: the scan loop polls `hb_task_should_stop` between windows, the
   worker is the only releaser, and the stop callback shows STOPPING until the
   task has ended. It needs the handle, which is why it comes second.
