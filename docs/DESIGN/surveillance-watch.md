# A7 SURVEILLANCE WATCH: study, plan, critical review

Section 5.2, A7. Job 1: "is this room watching me?" The survey's shape: devices by wireless signature, in confidence
tiers. Wi-Fi OUI and SSID prefixes for camera brands (Hikvision, Dahua, Axis, Wyze, Tuya, Ring, Verkada, Avigilon,
GoPro, Insta360), ALPR cameras (Flock and the traffic-camera vendors), body cameras (Axon-style SSID prefixes), camera
glasses (Meta and Snap BLE identifiers), and Bluetooth card skimmers. Every hit carries a tier: High (a vendor-assigned
prefix verified against the IEEE registry), Medium (a shared OUI or a name pattern), Low (a name or behaviour only).
Working: "2 High, 1 Low in 40 s", with rows and a one-line explanation of each tier, and the sentence that matters: "a
radio sweep cannot clear a room; a camera on 5 GHz, wired, cellular or asleep is invisible to this." Broken: the table
missing or stale reads DEGRADED and shows the table's date, because an old table silently loses detections. Absent:
the whole class of non-transmitting cameras, and the page says "no signal from a camera" is not "no camera".

## What the tree has, measured on 2027-01-01 at 306cf38a

- **A vendor table with a stated size and a stated limit.** `hb_oui.c` holds 48 prefixes from the IEEE MA-L registry
  fetched 2026-12-29, `hb_oui_count()` returns its size so a page can print it, and it refuses a locally administered
  address even when the prefix matches, because such an address was made up by the device and the vendor it copies is
  not the vendor that sent it. Measured: it holds Tuya twice and no Hikvision, Dahua, Axis, Wyze, Ring, Verkada,
  Avigilon, GoPro or Insta360. The surveillance table is a different table with a different job.
- **A passive Wi-Fi receiver.** `hb_hal_wifi_promiscuous()` drives the four defence pages, with the radio taken through
  `hb_lease_t` and given back through `hb_hal_radio_give_back`. Nothing in this path transmits.
- **The advertisement, parsed.** `hb_ble_adv.h` gives the company identifier, the 16-bit service UUIDs and Apple's type
  octet, from A6. Camera glasses and card skimmers are identified by exactly those fields.
- **Confidence, as a type.** `hb_conf_t` is `NONE, LOW, MEDIUM, HIGH` and the defence pages already draw it.
- **A findings writer with a rule of its own per detector.** `hb_findings_add()` and `hb_rule_t`; A6 added
  `HB_RULE_TRACKER` in the same shape A7's rule takes.

## What the tree does not have, measured

- **No surveillance signature table.** No Hikvision, Dahua, Axis, Wyze, Ring, Verkada, Avigilon, GoPro, Insta360,
  Flock or Axon identifier exists anywhere in `components/`. Measured by search, not assumed.
- **No date on the vendor table.** `hb_oui.c` names the fetch date in a comment, and a comment is not something a page
  can draw. The survey's DEGRADED state needs the date as a value the page reads.
- **No tier vocabulary on a page.** `hb_conf_t` exists and `hb_conf_name()` returns the words, but no page has drawn a
  hit with the sentence that says why it is that tier rather than another.
- **No optical path.** Nothing in this tree looks at light. The survey's "the optical check is the only thing that
  answers it" points at a capability this build does not have, so the page must say that too rather than imply the
  device can settle the question.

## The effect, decided

**None is added, and the reason is the same as A6's.** A Wi-Fi promiscuous receive and a BLE scan are both
`HB_EFFECT_RADIO_RX`: passive, no target, allowed with no scope. Two temptations are refused:

- **A new effect for "look for cameras".** Refused. It is the same act as listening, and an effect that names the
  purpose rather than the act would let a future page with a different purpose claim a different row for the same
  passive receive. The record says what the radio did, not what the page hoped to find.
- **`HB_EFFECT_CARD_WRITE` for a persisted table.** Refused for this unit. The table is compiled in, dated, and read;
  nothing about it changes at runtime, so there is nothing to write. The finding is the record, through
  `hb_findings_add()` with `HB_RULE_SURVEILLANCE`, a rule of its own with its false positives named.

## Plan, in the order the dependencies allow

1. **The table, with its date as a value.** A compiled table of the survey's vendors, each row carrying the prefix, the
   vendor, the tier and the evidence the tier rests on, plus a date constant the page draws. The tier is a fact about
   the row, not a judgement the page makes: High is a prefix assigned by the registry to that vendor, Medium is a shared
   prefix or a name pattern, Low is a name or a behaviour. A row whose evidence is not written down does not ship.
2. **The SSID patterns.** Camera brands ship default SSIDs with vendor prefixes (`IPC-`, `GW_`, `IPCAM-`). They are
   matched as patterns with their own tier, and a pattern hit is Medium at best, because a person can name their own
   network anything.
3. **The BLE side.** Camera glasses and card skimmers by service UUID and company identifier, through the parser A6
   built. The same rule: the identifier is the evidence, and a name is not.
4. **The radio share.** Wi-Fi and BLE cannot both hold the radio on this board. The page alternates on a stated
   interval, says which half of the sweep it is in, and reads DEGRADED when it could not take the radio at all.
5. **The page.** The count line first ("2 High, 1 Low in 40 s"), one row per hit with its tier and the evidence for it,
   the table's date, and the coverage line on every state.
6. **The frames.** A populated frame from a fixture that emits the vendor beacons, and the empty, stale-table and
   refused states, each read as pixels before the unit is called done.

## Critical review

- **A false positive here is an accusation.** "There is a camera in this room" is a claim about a person's home, a
  hotel room or a workplace. The tier is what keeps it honest, and the row must carry the evidence rather than the
  word: a prefix, a name pattern, a service UUID, each in the reader's view.
- **The table's age is part of the claim.** A table fetched in December 2026 is a statement about December 2026.
  Vendor prefixes are reassigned and new cameras ship weekly, so the page draws the date and the DEGRADED state exists
  for a table it cannot date.
- **The absent class is the bigger half.** A wired camera, a 5 GHz camera, a cellular camera and a camera that is
  asleep are all invisible to this page, and most cameras in a modern building are at least one of those. The coverage
  line says so on every state, and the optical check is named as the thing that answers it, with the sentence that this
  build has no optical path.
- **A sweep that transmits nothing is still a sweep a person points at a wall.** The page says what it does: it reads
  what the room is broadcasting, it joins nothing, and it sends nothing.
- **The radio share is the failure mode that matters.** Half a sweep that says it is half a sweep is honest; half a
  sweep drawn as a whole one is the defect this project keeps closing.

## What ships, and what this document is not

The table and the page landed. `hb_surv.c` holds the registry prefixes with their tiers, their short evidence and the
date, compiled from `oui.csv` fetched 2027-01-01; the name side is a second table at Medium at best. `app_surv.c` draws
the count first, one row per hit with its vendor, tier and evidence, the table's date and size, and the coverage line on
every state. `HB_RULE_SURVEILLANCE` is the record, written once per address for a High hit.

Read as pixels on t-deck: the populated frame is ALERT, "2 High, 2 Medium, 0 Low in 0 s", with Hikvision and Dahua High,
Tuya and a camera's default name Medium, a Table row "2027-01-01, 27 prefixes" and Coverage "signatures only; asleep
cameras unseen" / "no optical". The refused frame is DEGRADED, "refused: this device could not check the image it
booted", with the table and coverage rows under it. The empty frame is UNMEASURED, "heard no frame at all, no camera
signature yet - not the same as no camera", over the same table and coverage rows: a monitor that took the radio and
heard nothing is not a room with no camera in it, and the page says which of the two it is.

**The unmeasured state had a frame all along, and this document said it did not (corrected 2027-01-02).** A capture that
delivers nothing - the fixture's `surv-none` - draws the empty frame byte for byte: the two files came out with the same
hash on all five boards. That is the state's own frame, and a second name for the same picture is not a second state's
frame. What the empty frame could not say was the span: the band read "heard 0 frame(s) in 0 s", and the span is the
distance between the first frame and the last, so with no frames it claimed a sweep that lasted no time. It now says
"heard no frame at all". The populated frame still reads "in 0 s" for a reason that belongs to the fixture and not to
the page: it delivers its four sightings at one instant, so the span between them is zero - a capture that spaced them
would read differently, and no claim here rests on the zero.

The third reading is WATCHING, and it landed on 2027-01-02: six beacons from four prefixes the registry assigns to
other makers, with names no camera ships by default, so the page has a measurement to report and nothing in it. Read as
pixels on t-deck, the band carries "heard 6 frame(s) in 0 s, no camera signature among them" over Signatures "none yet",
the Table row and the Coverage row. That is the state between the empty frame and the alert, and it was the one state
of the page with no frame until the capture that produces it existed. Its zero span is the fixture's for the same
reason the alert frame's is: the capture delivers at one instant, and the page reports the distance between the first
frame and the last.

What is not here, and the page says so rather than leaving it out: the BLE side (the company identifiers and service
UUIDs the survey names are the Bluetooth SIG's, not the IEEE registry's, so no row exists for the glasses or the
skimmers), and the optical path.

## What the page must say it cannot see, in the page's own words

The coverage line is on every state, including the ones with rows in them: "wireless signatures only - a camera that is
wired, on 5 GHz, cellular or asleep is not seen, and no radio sweep can clear a room; the optical check is the only
thing that answers it, and this build has no optical path". The count line says how long the sweep ran and what it
heard, because "2 High in 40 s" and "2 High in four minutes" are different measurements. The DEGRADED state says which
half of the sweep it could not take, and the table's date sits beside the count, because a table that cannot say when
it was written is a table whose misses cannot be explained.
