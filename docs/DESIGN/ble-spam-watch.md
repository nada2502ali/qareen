# A9 BLE SPAM WATCH: study, plan, critical review

Section 5.2, A9. Job 4: "why do my phone and laptop keep offering to pair with things?" The survey's shape: advertising
floods in the three payload classes that cause popups - Apple Continuity (Nearby Action and Proximity Pairing), Google
Fast Pair (service data 0xFE2C) and Microsoft Swift Pair - and the discriminator is not one packet but the rate: many
distinct advertiser addresses emitting the same class inside a short window. Working: "83 advertisements in 20 s from 61
distinct addresses, Fast Pair payload" with a per-class breakdown. Broken: a scan duty reduced by radio sharing reads
DEGRADED with the duty it got, because a lower duty looks exactly like a smaller flood. Absent: a genuine pair of
earbuds advertising normally - the threshold has to leave a normal room quiet, and the page shows the baseline rate it
learned.

## What the tree has, measured on 2027-01-02 at ac9f384b

- **The advertisement, parsed, with the three fields this needs.** `hb_ble_adv_t` carries the manufacturer company
  identifier, the 16-bit service UUIDs (declared and from service-data elements, so Fast Pair's 0xFE2C arrives here) and
  Apple's type octet, which is what separates Continuity's Nearby Action from its Find My payload. `hb_ble_adv_parse()`
  is in core and is already fed by a hostile-advertisement test, because these bytes come off the air.
- **A scan that returns addresses, RSSI and the parsed advertisement.** `hb_hal_ble_scan(ms, &count)` runs the scan and
  `hb_hal_ble_results()` hands back the table; the tracker page (A6) and the BLE page both use it.
- **A page that already draws BLE rows**, in `app_tracker.c`, and the sheet idioms A7 and A8 use: a band sentence, rows
  with a tier colour, a footer.
- **Confidence and rules.** `hb_conf_t` and `hb_detect.h`'s rule enum, which A6, A7 and A8 each added to.

## What the tree does not have, measured

- **No classification for the three classes.** Nothing in `components/` names Fast Pair, Swift Pair or Apple
  Continuity: measured by search. The Apple type octet is parsed and only Find My's 0x12 is compared against anything.
- **No count of advertisements, only a table of addresses.** `store_dev()` in `hb_hal_ble.c` keeps one row per address,
  overwrites that row's advertisement when the same address speaks again, and stops adding rows at `MAX_BLE`, which is
  24. So the number the page could print today is the number of distinct addresses up to 24, and the number of
  advertisements - the rate, which is the whole discriminator - is thrown away at the first sighting. A flood of 61
  addresses would read as 24, and the survey's sentence "83 advertisements in 20 s from 61 distinct addresses" cannot
  be drawn from this instrument at all.
- **No duty, and no window.** `hb_hal_ble_scan()` is given a duration and returns a count; nothing reports how much of
  that window the radio was actually scanning, which is the fact the DEGRADED state exists to show. The survey's
  "reduced by radio sharing" is real in this tree - the Wi-Fi monitor and the BLE scan contend for one radio - and
  nothing measures it.
- **No baseline.** No page learns what a quiet room looks like, so no page can say whether what it sees is more than
  the room's own noise.

## The effect, decided

A scan and a count, and nothing else. The page transmits nothing, writes one finding through `hb_findings_add()` when a
class passes the threshold, and holds no history beyond the window it is measuring. There is no radio lease to take:
the BLE scan is not the Wi-Fi monitor, and the contention that matters is measured rather than reserved.

## Plan, in the order the dependencies allow

1. **`core/hb_spam.{c,h}`: the classifier, and the rate.** A class for a parsed advertisement - Apple Continuity's two
  types, Fast Pair's service UUID, Swift Pair's company identifier - and a window that counts advertisements and
  distinct addresses per class. In core so a host test can feed it a flood without a radio.
2. **The instrument: count what the table throws away.** `hb_hal_ble.c` gains a counter of advertisements seen and of
  distinct addresses seen, past the 24-row cap, and reports the scan window and the time it actually spent scanning.
  This is the piece that makes the page's sentence true rather than plausible, and it is device-only code, so the host
  fixture has to produce the same numbers for the frame.
3. **`app_spam.c`.** The count first - "83 advertisements in 20 s from 61 distinct addresses" - then one row per class
  with its rate and the addresses it came from, the baseline the page learned while the room was quiet, and the three
  states: QUIET, FLOOD, and DEGRADED when the duty fell below what the window asked for.
4. **The frames.** Populated (a flood in one class), empty (a room with nothing in it), degraded (the duty line), each
  with the words `check_populated.py` requires and a `scroll_pages.txt` line if it scrolls.
5. **The rule**, `HB_RULE_SPAM`, recorded when a class passes the threshold, with the rate in the record.

## Critical review

- **The cap is the first thing to fix, not the last.** A page that draws "24 distinct addresses" while 61 spoke is
  wrong in the direction that matters: it understates a flood. The counter has to be in the HAL, not computed from the
  table.
- **A lower duty and a smaller flood look identical**, which is why the duty has to be measured and drawn. If the
  measurement cannot be made on this box, the page says the duty is unknown rather than drawing a quiet room.
- **A genuine pair of earbuds is not an attack.** The threshold is what keeps the page honest, and it cannot be a
  number picked to make the demo work: the page shows the baseline it learned and the rate it measured, so a reader
  can see the two numbers the verdict rests on.
- **The classes are a closed set.** A flood in a payload class this build does not classify is invisible here, and the
  coverage line says so rather than implying the airspace is clean.

## What ships, and what this document is not

Nothing of A9 ships yet. This is the study, written before the unit, measured against the tree at ac9f384b; when the
unit lands this section is rewritten to what landed, in the same way A7's and A8's were.

## What the page must say it cannot see, in the page's own words

"Three advertising classes only - Apple Continuity, Fast Pair and Swift Pair. A flood in another payload, or one whose
packets arrive cut short, is not counted here, and a rate is what this page reads: it says what the room is doing, not
what anyone intended."
