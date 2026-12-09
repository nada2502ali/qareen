# Item 25: the card and the Terminal - what the tree already settles

Status: study only. No code. Written at e40d064.

Item 25 asks for five things (docs/PLAN/QUEUE.md:762-768) and says four questions have to close in
`docs/DECISIONS.md` before any code. Reading the tree first changes the item in two places: one of the five is
already built and gated, and one of the four questions is already answered in DECISIONS. Both are worth recording
before anyone plans work that would redo them.

## Already built and gated: keyboard input in the Terminal on a keyboard board

The item's first piece - "keyboard input in the Terminal on keyboard boards" - works and is held by a gate.
`host/render/typed_proof.sh:11` runs `HB_BOARD=t-deck HB_TYPE=hello ./render typed terminal` at three simulated poll
costs and fails unless the field holds `hello`; the gate is `typed` in host/render/Makefile:139 and runs in the fast
set. The T-Deck is a keyboard board (keypad indev plus the trackball), so this is the item's own population. Q460 closed: a keystroke used
to arrive as a press on the focused widget, so no character reached any field.

What is *not* proven: a real keyboard on glass. The gate is a simulated poll cost on the host, and the item's
`card` half is what would prove the physical keys. The queue's item text is behind the tree on this piece.

## Already answered in DECISIONS: key storage, and what stays plaintext

- `docs/DECISIONS.md` (the sealed-form entry, ~994-998): "The card encryption root is an eFuse HMAC key (purpose 8)
  burned at provisioning. Card initialisation is refused by name on an unprovisioned device." That is the answer to
  the item's first question, including its failure mode: an unprovisioned part refuses by name rather than falling
  back to a key on flash.
- The same entry fixes the sealing boundary: "Metadata and the evidence chain stay plaintext while artefacts are
  sealed", because a client's ability to verify the record outranks secrecy about what was done.
- The same study records that the DS peripheral on this part is RSA-only (TRM v1.8 ch. 22, no ECDSA), which
  constrains any signature scheme chosen for the library below.

So the first question does not need re-deciding; it needs the code that the decision already describes.

## Still open, and the order to take them

1. **The card fills mid-write.** The log path writes `fprintf` then `fflush` inside the mutex on the same card the
   record needs (Q279, band 5, needs a card for its numbers). The design question can be settled without a card:
   what the writer does at the cap, what the page says, and whether the record write is refused before the log
   write can consume the space it needs.
2. **How the library is signed and updated.** Constrained by the RSA-only DS above and by what the trust store
   already holds (`hb_trust_fingerprint()`, `hb_boottrust_card.c`). This decides the container in 4.
3. **The sealed form: our own container or a filesystem-level scheme.** Depends on 1 and 2: the container has to be
   writable when the card is nearly full and verifiable by a client without our tooling, and DECISIONS has already
   put the metadata outside it.
4. **The card read on first insert, the erase behind a yes, and the device recognising its own card.** This is the
   UI half and it is the one that needs a card, so it comes last and nothing above waits on it.
5. **The filtered tool library with every refusal recorded.** Depends on 2 and 3 for signing and storage, and on
   the console's existing refusal path (`hb_console.c`) for what "recorded" means.

The cheapest first step is 1's design: it is a decision about a writer and a page, it needs no card to write down,
and both 3 and 5 get easier once the cap behaviour is fixed.

## The log at the cap, read at 0033fb9 (hb_log.c)

The first open question - what happens when the card fills mid-write - is half answered by the log path already, and
the half that is answered is worth writing down before anyone designs a second mechanism beside it:

- **A floor, not a guess.** `HB_LOG_MIN_FREE_KB` is 512 KB and the hysteresis is 64 KB (`HB_LOG_HYST_KB`), measured
  every 32 writes whether or not a handle is open (hb_log.c:192-220). Under the floor the log sets a sticky
  `s_blocked`, closes the handle and counts the drop; above floor plus hysteresis it clears and says so. A volume
  that cannot be measured is treated as a volume with no room (hb_log.c:196-205), which is the correct direction:
  the failure of the measurement must not become permission to write into the reserve.
- **Both transitions reach the ring.** A block and a recovery each push a line the page can read (hb_log.c:213-220),
  because a state that changes on the glass and says nothing is one a reader cannot act on.
- **The cap is on the file, and it holds when rotation cannot.** `log_rotate_if_needed()` drops the oldest
  generation rather than let the file grow past its cap when it cannot be moved aside (hb_log.c:68-79).
- **A failed open is counted and said once**, and `hb_log_persisting()` answers no until a handle exists
  (hb_log.c:255-275), so the page cannot say "persist: on" while every line goes nowhere.

So the 512 KB floor is already the reservation the record needs: the log stops before the card is full, which is
what makes "the record write is refused before the log can consume the space it needs" a question about the record
writer and not about the log.

What the decision still needs: where a record append reports a short write or a full volume (the append lives
outside hb_chain.c, which is chain arithmetic only), and whether that answer is the same one the page prints. That is
the next read, and it is the one that turns this from a study into decision 1.
