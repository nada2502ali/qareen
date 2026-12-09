# Deferred: everything parked because there is no board in hand

What this file is for: the case for a real board, in one place. Every line below is something this project
asserts, or cannot assert, because the measurement needs hardware we do not have. Grouped by what would settle it,
because that is the unit a person can act on.

Each line carries three things:

- **asserted today** - what the tree, the docs or a host gate currently claims;
- **to measure** - the observation that would settle it;
- **if it comes back the other way** - what changes. A line without this clause is a line nobody will act on when
  the hardware arrives, so there are none.

Nothing here is a defect list. Defects live in `docs/REGISTER.md`; this is the part of the register that the
instrument cannot reach, plus the things no audit has been able to score at all.

## Needs a working radio

**R1. Radio transmit has no call site.** Asserted: `HB_EFFECT_RADIO_TX` declares `scope_token` and the gate would
decide it, but a comment at `hb_hal_wifi.c:143` says it is "not a default" and nothing calls it. To measure: one
transmit through the gate on a board, with the frame captured by a second receiver. If it comes back the other
way: the effect's authority row and its permission bit are describing a path that does not exist, and the register
row closes as `absent` rather than `unreachable`.

**Cheapest instrument:** a second receiver to capture the transmit - an RTL-SDR and a laptop, which is a bench, not a lab.

**R2. The driver's delivery order.** Asserted: the parser's rules assume management frames arrive in the order the
driver hands them over, and `hb_detect_feed_raw` is called from the promiscuous callback. To measure: a capture of
the callback order against a known air sequence (a beacon storm, a deauth burst). If it comes back the other way:
every window-based rule (twin baseline, deauth threshold, probe flood) is measuring the driver's buffering rather
than the air, and the rules need to key on the frame's own timestamp.

**Cheapest instrument:** the same RTL-SDR and a laptop, plus a known air sequence: a spare router and a script. Cheap.

**R3. Whether a scan sees what the parser says it does.** Asserted: `app_ble.c` draws "No devices seen yet" after a
refused acquire (`:19-22`, Q352) - a statement about the radio environment made without a scan. To measure: a
refused acquire on a board, with a known advertiser present. If it comes back the other way: the page is truthful
and the row is the sentence, not the fact; if it comes back as we expect, the page must say "could not start the
scan: radio busy" and never an empty list.

**Cheapest instrument:** a board with a second radio holding it, and a known advertiser - a phone will do.

**R4. The management AP and the net layer's refusals.** Asserted: the console's AP and transfer replies, and the
web layer's refusal codes, are exercised only against stand-ins (ten `hb_netmgr` fakes in `stubs-allowed.txt`).
Q220 closed adds that every web refusal answers 401, including "file transfer is off". To measure: a client against the
real AP, one request per refusal. If it comes back the other way: the refusal codes are correct and Q220 closed is a
wording row; if not, an operator cannot tell "wrong token" from "feature off".

**Cheapest instrument:** a laptop with a browser and the board. Nothing else.

**R5. The token's transport under a real browser.** Asserted: the management token travels as a URL query
parameter, is logged by the framework at DEBUG, and has no rotation (Q359). To measure: a browser session against
the device with the log at DEBUG, and a leak drill. If it comes back the other way: the DEBUG line is the only
exposure and the row shrinks; if not, rotation is the minimum fix and a leak forces a config erase, which Q349 closed
records as destroying the evidence chain.

**Cheapest instrument:** a laptop, a browser, and a second machine acting as the proxy whose log we care about.

## Needs a card

**C1. The storage paths.** Asserted: the inbox, the evidence chain and the case directories are written through
one temp-check-rename shape, verified by reading the code and by host tests with a stub filesystem. To measure: a
real card, a full card, and a card removed mid-write. If it comes back the other way: the "no record, no effect"
refusal (HB_GATE_REFUSED_UNRECORDED) is protecting a path that fails differently, and the recovery document needs
the real failure mode.

**Cheapest instrument:** a card, a card reader and a board.

**C2. A read-back that has only round-tripped in RAM.** Asserted: `hb_config`'s get/set are exercised only through
a RAM map in six suites (Q366), so nothing has proved a value survives a write. To measure: set, power cycle, read.
If it comes back the other way: every setting the operator changes is per-boot and the settings page is lying about
persistence; if it holds, Q366's fake becomes a regression guard rather than the only test.

**Cheapest instrument:** a board, a card and a power switch.

**C3. Format and removal encryption.** Asserted: `RECOVERY.md` documents the targeted erase route
(`esptool erase_region 0x9000 0x6000`) and the full erase that destroys the storage partition at `0xC20000`. To
measure: a board, an erase, and an attempt to read what was there before. If it comes back the other way: the
recovery document's central promise - that a targeted erase keeps the evidence - is false for the region it names.

**Cheapest instrument:** a board, a card reader and esptool - the same tools RECOVERY.md already tells an operator to use.

**C4. The boot trust chain against a real manifest.** Asserted: the manifest decision, the unverifiable state and
the refusal pages are exercised against stubs (`hb_boottrust` fakes). To measure: a signed manifest, a tampered
image, and a device with no key. If it comes back the other way: the difference between "wrong" and "cannot check"
- the whole reason `HB_GATE_REFUSED_IMAGE_UNVERIFIED` exists - is untested on the path that draws it.

**Cheapest instrument:** a board, a signing key we already have, and a way to flash an image we have tampered with.

**C5. The log's cost on the card.** Asserted: every log line fsyncs inside the mutex on the evidence card (Q279).
To measure: a card's write latency under the real logging rate, and whether a burst of findings stalls the UI. If
it comes back the other way: the log's own design is the reason the device misses frames, which no host gate can
show.

**Cheapest instrument:** a card and a stopwatch for the visible stall; a logic analyser if the question is the latency itself.

## Needs a spectrum analyser

**S1. Whether an emitted signal is the signal the code intends.** Asserted: nothing, on any path that transmits.
To measure: the emitted waveform at the antenna, against the parameters the code set. If it comes back the other
way: the transmit side is a code path with no measurement behind it at all, and every claim about what the device
can put on the air is unverified.

**Cheapest instrument:** an analyser or a calibrated receiver at the antenna, which is the expensive one. Honest answer: this may cost more than the claim is worth today, and the file should not imply we are one purchase away from knowing.

**S2. The receive claims: what a detection actually means.** Asserted: the rule engine's vectors are host frames;
the CSI baseline follows a room slowly and spikes above twice it. To measure: a known emitter at a known distance,
and a null room. If it comes back the other way: the detection rules are measuring the receiver, not the air, and
the pages that show them are the Q352 class in its most expensive form.

**Cheapest instrument:** a quiet building and a spare router as the known emitter at a known distance. Cheap, and it is the cheapest real measurement here.

**S3. The Sub-GHz receive path.** Asserted: nothing, because there is no receive path to measure.
`hb_hal_subghz_status()` answers "CC1101 answers on SPI, no receive path yet" (`interfaces/hb_hal_subghz.c:25`), no
frame parser exists anywhere in the tree, and the app draws module status only (`src/apps/app_subghz.c:14-20`); the
register row C12 is a STUB. To measure: a known 433 MHz transmitter, decoded, once there is a receive path to decode
it with. If it comes back the other way: the measurement is the specification for that path rather than a correction
to this row, because the claim has no code behind it yet.

**Cheapest instrument:** a cheap 433 MHz remote and a receiver. Cheap.

## Needs a person using the device

**P1. The pages that are truthful but cannot explain a failure.** Asserted: five instances of Q352 where a refusal
is invisible on the screen that offers the action. To measure: an operator, a locked device, and no briefing - can
they tell a refusal from a silence? If it comes back the other way: the pages are fine and the row is a wording
row; if not, the refusal text is a product surface, not a log line.

**Cheapest instrument:** one person who has not read the source. No instrument at all, and it is the only way to answer it.

**P2. The demonstration pages and the counters they move.** Asserted: `hb_scope_allows()`'s only caller is a loop
over three hardcoded demo addresses, and the counter it increments is the "Out of scope" figure on Mission Center
(Q363). To measure: a person reading the page and saying what they think the number means. If it comes back the
other way: the number is understood as a demo figure and only the label changes.

**Cheapest instrument:** one person, same - and the question is what they think the number means, not whether it is right.

**P3. The lockout and the PIN's recoverability.** Asserted: five tries, doubling backoff capped at 15 minutes,
counters in NVS. To measure: an operator locked out, with the recovery document in hand and no engineer. If it
comes back the other way: the recovery route is theoretical, which is the worst outcome for a device whose only
presence proof is a PIN.

**Cheapest instrument:** one person, a board, and RECOVERY.md in their hand. No engineer in the room.

**P4. The console's line discipline.** Asserted: `hb_console_line` is written and has no caller in any harness
(Q333). To measure: a person at a serial lead, typing, with the line editor wired in. If it comes back the other
way: the console has never been driven by the function built to drive it.

**Cheapest instrument:** a serial lead and a person at a keyboard.

**P5. What an operator does when a credential leaks.** Asserted: nothing - there is no rotate command, no expiry,
and the only remedy is a config erase that destroys the evidence (Q359). To measure: a person told the token leaked,
asked what they would do. If it comes back the other way: rotation is a nice-to-have; if not, it is the first fix
in that row, which is what the auditor recommended.

**Cheapest instrument:** one person asked a question. Nothing to buy.

## Not hardware, but not measured either

These are here because they are in the same condition - asserted and never observed - and a board would not settle
them either.

- **Q323** - the tracked repo graph still names the old record key. A graph regenerated from the tree settles it;
  it is an instrument problem, not a device problem, and it may already be settled by the next cold run. Checked
  at 9bb6446: the graph artefacts are not in this working copy, so the row stands until that regeneration is run
  and diffed - it moves out of this section the moment the regenerated graph names the new key.
- **Q279** - the per-line fsync is a card question (C5) and also a design question: the log's rate is a choice.
- **Q360** - the class row: a record true when written may mislead when read, one closure per effect. `FORMATS.md`
  now carries the table; the closures are code, not hardware.
