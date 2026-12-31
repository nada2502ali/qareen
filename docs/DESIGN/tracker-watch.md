# A6 TRACKER WATCH: study, plan, critical review

Section 5.2, A6. Job 3: "is something following me?" The survey's shape: BLE advertisements in the tracker families -
Apple Find My (company ID 0x004C with a Find My payload), Samsung SmartTag (service 0xFD5A), Google Find My Device
(0xFEAA), Tile (0xFEED/0xFEEC) - logging address, RSSI and first and last seen, then applying the stalking heuristic from
the literature: the same signature seen across at least three detections, over at least thirty minutes, with a large
change in position. Alerts once, then shows the evidence trail. Working: "one AirTag-like device seen 6 times over 41
minutes, strongest when you moved, weakest at your desk". Broken: a Wi-Fi app holding the radio, so the page reads
DEGRADED and says it is scanning at reduced duty, because a missed tracker is the failure mode that matters. Absent: a
tracker that stops advertising, or one whose address rotation defeats the signature match. This is a tripwire, not a
guarantee, and the screen says so.

## What the tree has, measured on 2026-12-31 at a5b24851

- **A passive BLE scan.** `hb_hal_ble_scan(ms, &count)` in `interfaces/hb_hal_ble.c:79` runs NimBLE discovery with
  `.passive = 1`, so no SCAN_REQ leaves the device, and it says why in its own comment: an active scan is a
  transmission. `hb_hal_ble_results()` copies out up to the table's bound. This is the measurement A6 needs and it is
  already passive, which is the reason A6 needs no new effect.
- **A page that lists advertisers.** `src/apps/app_ble.c` draws the sheet's scan run: the count, one row per advertiser
  with its address prefix and a four-bar RSSI meter, STOP and BACK. It has no connect and no pairing path, and the page
  offers neither.
- **A radio lease.** The defence pages take the radio through `hb_lease_t` and `hb_hal_radio_give_back`, with the owner
  string as a label only. The "Wi-Fi app holding the radio" case A6 has to survive is the lease this tree already has.
- **A findings writer.** `hb_findings.c` keeps one count per rule, exact and unbounded, and a ring of the last
  `HB_FINDINGS_RING` (12) findings in full. `hb_finding_t` carries the rule, severity, confidence, counts, window and
  the addresses it is about.
- **A host fixture for the absent case.** `sweep.sh` renders `app-ble` against a denied scan (`app-ble.layout` beside
  `app-ble.ppm`) and `check_ble_scan_pair.py` reads the pair.

## What the tree does not have, measured

- **The advertisement is thrown away.** `hb_ble_dev_t` is `{char name[24]; uint8_t addr[6]; int8_t rssi; uint8_t
  addr_type;}`, and `store_dev()` parses `d->data` for the local name and nothing else. The company ID, the service
  UUID list and Apple's payload type are dropped at the HAL boundary. Measured again: there is no `0x004C`, no
  `0xFD5A`, no `0xFEAA`, no `0xFEED` and no occurrence of "tracker" in `components/` outside a comment in
  `app_defense.c` about dwell time. A6's classification cannot be written against today's struct; the capture is the
  first thing the unit changes.
- **The host fixture produces advertisers with no advertisement in them.** `HB_FAKE_BLE=1` fills five rows through
  `hb_hal_ble_results` - a keyboard, a pair of buds, a phone, a nameless beacon and a board - and `main_render.c:1921`
  sets it for the `ble` scene, so `app-ble` does have a populated frame. What none of those rows carries is a payload:
  the fixture fills a name, an address and an RSSI because those are the fields the struct has. A tracker row is
  impossible from it, so the fixture's tracker case has to be built on the capture, not beside it.
- **No rule for a BLE finding.** `hb_rule_t` in `hb_detect.h` is the 802.11 rule set: deauth, beacon, probe, the twin
  family (BSSID, security, baseline, many-SSID), the storm pair, and R5 open downgrade, ending at
  `HB_RULE_OPEN_DOWNGRADE` before `HB_RULE_COUNT`. A tracker is not one of those, and adding it to the Wi-Fi rule enum
  would make the rule table claim an 802.11 rule that reads a BLE advertisement.
- **No memory across scans.** The HAL's table is the last scan's table (`s_ndev = 0` at the start of every scan), and
  `hb_baseline.h` is RAM-only and holds networks, not advertisers. "Seen 6 times over 41 minutes" is a claim about a
  history the tree does not keep.

## The effect, decided

**None is added.** A BLE scan is `HB_EFFECT_RADIO_RX` (`HB_AUTH_PASSIVE`, no target), which is what a passive receive
is: it acts on nothing outside the device, it names no target, and the register allows it with no scope. Two nearby
temptations are refused, and both refusals matter:

- **`HB_EFFECT_SCOPED_APP` with the tracker's address as the target.** Refused. The address is not known before the
  scan, and a target invented after the fact is the record naming an act the operator did not choose. `radio_rx` names
  no target for exactly this reason, and A5's probe is the opposite case: a host that exists before the connect.
- **`HB_EFFECT_CARD_WRITE` for a persisted history.** Refused for this unit, not because a write is wrong but because
  the page does not need one: the heuristic runs over thirty minutes, which is shorter than any session in which a
  person is carrying the device and watching the page. The history lives in RAM, the page says "since this screen
  opened", and the day the history is written to the card it is a `CARD_WRITE` with its own record and its own row.
  A file of the trackers that followed someone is the last thing that should appear on a card without a record.

The record A6 does write is the finding: `hb_findings_add()` with a new rule, so "the page says a tracker followed me"
is a fact in the chain rather than a sentence the page composed. That rule is a `hb_rule_t` row of its own, not an
802.11 rule reused, and `hb_rule_false_positives()` gets a sentence for it in the same commit.

## Plan, in the order the dependencies allow

1. **The capture, in the HAL.** `hb_ble_dev_t` grows the fields the classification reads: a company ID, up to four
   service UUIDs, and the payload type byte for the Apple family, all parsed from `d->data` under the same two bounds
   `store_dev` already applies to the name (the element ends inside the advertisement, and the copy is clamped to what
   is left of it). An advertisement is attacker-controlled, so every length is checked before it is used, and the parse
   has a fixed bound so a hostile advertisement cannot make the work unbounded.
2. **The signature table.** Four families, each a match on what identifies it: Apple's company identifier *with* the
   Find My payload type 0x12, SmartTag's 0xFD5A, Google's 0xFEAA, Tile's 0xFEED/0xFEEC. The table lives beside the
   detector, not in the app, and its rows are the four the survey names. Nothing is inferred from an address prefix,
   because a tracker's address rotates by design. This step first said "a bare company ID is Medium", and the code
   does not do that: an iPhone advertises Apple's identifier with type 0x10 and a Samsung phone advertises Samsung's,
   so a bare identifier classifies as no family at all. A confidence tier that fires on every phone in the room is a
   false positive with a label on it.
3. **The history.** A small table in RAM, one row per signature seen in this screen's life: first seen, last seen,
   detections, strongest and weakest RSSI, and the address each sighting carried. A tracker that rotates its address
   is matched on its signature, not on the address, and the row says how many addresses the signature arrived under.
4. **The heuristic.** Alert when one signature has at least three detections across at least thirty minutes with a
   stated change in RSSI between the first and last sighting. The numbers are in the code and on the page, and the
   page says what the alert means: a tracker broadcasting near you for that long, not a person following you.
5. **The host fixture.** `HB_FAKE_BLE` with the cases the page's sentences need: a tracker heard repeatedly over a
   compressed clock, a tracker heard once (no alert), an unrelated advertiser, and a scan refused. A fixture that can
   only produce the alerting case would let the other three ship untested, which is the defect A5's socket fixture was
   written to avoid.
6. **The page and its populated frame.** The sheet's idiom, the verdict sentence in a band above the body, one row per
   signature, and the evidence trail for the alerting one. The populated frame comes from the fixture above, and the
   empty frame stays because "nothing is broadcasting a tracker signature" is a state the page must also get right.

## Critical review

- **The false positive is a person.** A pair of earbuds, a find-my-keys tag on someone's own keys, a neighbour's Tile
  in the next flat: all four families are consumer products, and the heuristic will fire on any of them if the person
  stays still long enough. The page's sentence has to be about the advertisement, not about intent, and the alert has
  to be once, not once a minute.
- **RSSI is not position.** The survey's heuristic says "a large change in position", and this tree has no position:
  RSSI is a rough distance with a body in the way. The alert condition is therefore a change in RSSI with the words
  "signal strength, not position" beside it, and the row carries the readings rather than a distance.
- **Address rotation is the designed case, not the edge case.** Every one of these families rotates its address every
  few minutes to defeat exactly this page. Matching on the signature is the only thing that works, and the page must
  say that a tracker whose payload we do not recognise is invisible to it, however close it is.
- **A tracker that stops advertising wins.** The absent case in the survey, and the reason the page is a tripwire. The
  coverage line says it on every state, including the alerting one.
- **The radio is shared.** Wi-Fi promiscuous mode and a BLE scan cannot both hold the radio on this board. The page
  reads DEGRADED and says the duty is reduced, because a scan that runs at a quarter of the time and does not say so
  is a page claiming a coverage it did not have.
- **A screen that keeps a list of what followed you is itself sensitive.** RAM-only, cleared when the page closes, and
  the page says so. The chain gets the finding, not the list.

## What ships, and what this document is not

Everything above landed, in the order it set: `hb_ble_adv.c` (the advertisement parsed once, in core, with the bound
proven red by deleting it), `hb_tracker.c` (the four families, the RAM history, and the condition, each of its three
numbers proven red on its own), `app_tracker.c` (the page, `HB_RULE_TRACKER` with its false positives named, and the
finding written on the scan that crosses the condition), the fixture's cases and the frames. The decision held: A6
adds no effect, the scan is `HB_EFFECT_RADIO_RX`, and the only record it writes is the finding.

What the frames show, read as pixels: the quiet state is QUIET, "heard 0 advertiser(s), 0 with a tracker signature - a
claim about this scan, not the room"; the alerting state is ALERT, "heard 3 times over 31 min, signal -80 to -68 dBm -
signal strength, not position", with a "Find My tag" row marked ALERT and the condition and coverage rows under it.

What is reachable but has no frame of its own yet: `HB_FAKE_BLE=once` (a tracker heard once, no alert) and
`HB_FAKE_BLE=refused` (the scan refused). Both are states the page draws; neither is in the record. The study's
remaining honest gap is that: a state a page can reach and the record does not show is the next frame to take, not a
finished one.

This document is still the study and the plan; what it decided is now what the tree does, and the paragraph above is
where it says so.

## What the page must say it cannot see, in the page's own words

The coverage line is on every state, not only the empty one: "advertisements only - a tracker that has stopped
advertising is not seen, a tracker whose payload this build does not recognise is not seen, and a rotated address is
matched on its signature rather than its address". The alert's sentence is about the advertisement: "this signature was
heard N times over M minutes, and the signal went from X to Y dBm", with "signal strength, not position" beside the
numbers. The empty state says "nothing broadcasting a tracker signature in this scan", which is a claim about the scan
and not about the room, and the DEGRADED state says the radio was shared, so the scan covered part of the time it
claims.
