# NEIGHBOURHOOD (A4): study, plan, review

Register row for the work: A4 from the survey's 5.2, next in its order after A1, A2 and A3 - which are closed, and after
Q877, which gave the three of them a record. Why A4 is next now: it is the fourth line of the survey's own order, it is
the first of the remaining modules that reads the beacon table the defence apps already fill, and it is the one the
survey calls the least differentiated - so it goes after the three that were not.

## Study: what the survey asks for

Section 5.2, A4. Job 1 and 2: "what is around me and is any of it badly configured?" An inventory of visible APs: SSID
(including hidden, via probe responses), BSSID, channel, RSSI trend, encryption (open / WEP / WPA2 / WPA3 /
transitional), WPS enabled, PMF required, vendor from OUI, and per-channel frame load. Flags: open or WEP networks, WPS
on, and any AP that looks like an attack tool by SSID (the tripwire list). Working: a sortable list with the flags on
the row, and a per-channel load bar honestly labelled "frames per second and estimated airtime", not dBm. Broken: OUI
table missing from SD, the vendor column shows "unknown" and the screen says the table is missing rather than implying
the vendor is unknown. Absent: 5 and 6 GHz APs do not appear; the coverage line states it. Bruce difference: Bruce's
"Information" and wardriving cover the scan; the difference here is the flags, the posture language and the honest load
metric - a re-implementation with a decision layer, and worth saying so.

## Understanding: what the tree has, and what it does not

Has: the beacon path and the `ssid_ev_t s_ssid` table keyed on (name, address) with `cls` (the security class), `pmf`,
`chan`, `last_seen` and the named flag; `hb_sec_class_t` already distinguishes open, WEP, WPA2, WPA3, transitional and
unknown; `hb_class_mismatch` compares classes and channels; the record writer Q877 added, which takes a finding and
writes it with its rule's coverage; the three-state page shape and the band.

Does not have, and A4 needs each of these:
- **RSSI per AP.** `hb_frame_t` carries rssi, but no table stores it. A single frame's RSSI is noise; the survey asks for
  a trend, so the table needs a decaying average and the time of the last sample.
- **WPS.** Nothing parses the WPS vendor element (221, type 0x104A). Its presence is a flag; its absence is not "off",
  because a beacon may simply not advertise it.
- **OUI.** No vendor table at all. The survey's broken case is written as if one exists on SD; it does not exist yet.
- **Per-channel load.** No per-channel frame counter. The detector counts frames per rule, not per channel.
- **The tripwire list.** No name list.

## Plan

1. Extend the AP table (`s_ssid`) with `rssi_avg` (an EWMA at 1/8), `rssi_last_ms`, `wps` (from the vendor element) and
   `frames` (beacons heard for this address). The table is the inventory; a second table would be a second answer.
2. A per-channel counter, 14 channels, decaying over the same window as the storm rule, so the load bar is frames per
   second over the dwell and not a lifetime total.
3. OUI: a small compiled table of prefixes for the vendors a home network actually contains. **What ships: 48 prefixes
   over 36 vendors, in `hb_oui.c`, about 1.7 KB of source and a few hundred bytes of flash, taken from the IEEE MA-L
   registry (oui.csv, fetched 2026-12-29) with short labels written for a 6-row page.** The row reads the vendor when the
   table holds the prefix, and otherwise reads "unknown, 48-prefix table" - the number is `hb_oui_count()`, so the page
   cannot say a count the table does not hold. **Not built: the file on the card.** A card table would make the answer
   depend on which card is in the slot, and nothing on this page reads the card today, so the compiled table is the only
   source and the row says so. A locally administered address (first octet's 0x02) reads nothing even when its first
   three bytes match an entry: a randomiser or a soft AP makes that address up, and naming the vendor it copies would be
   the page saying who is transmitting when nobody knows.
4. WPS parsing in the beacon element loop: vendor IE 221 with type 0x104A. A row reads "advertised" or "not advertised",
   never "off".
5. The page: a list sorted by channel then by signal, one row per AP with its flags; a channel-load section labelled
   "frames per second, estimated airtime"; the coverage line on every state; and the DEGRADED state when the radio is
   not held.
6. New rules for the record: open or WEP network seen (posture), WPS advertised, tripwire name. Each fires once per
   address per session and goes through hb_finding_record_drain() like the other three apps.
7. Tests red first: the RSSI average (one sample, then a run of samples, against a hand-computed value), WPS advertised
   versus not advertised, the OUI lookup's three answers (compiled, card, unknown), the per-channel counter's decay, and
   the flags on a rendered frame.

## Critical review, and what changed

- **"Sortable list" cannot mean re-sorting under the ring.** A list that reorders while a person walks it with a ring is
  unusable: the order is fixed when the page opens and on an explicit refresh, and the row order is channel then signal.
- **Absence of the WPS element is not "off".** A beacon that does not advertise WPS may still have it; the row says
  "not advertised", and the tripwire language stays "looks like" rather than "is".
- **Airtime is an estimate and the label says so.** The receiver hears one channel at a time, so load is per dwell; the
  page carries the dwell beside the bar, or the number cannot be compared to the next one - the same defect the storm
  page's window row exists to prevent.
- **The OUI table is a short table with an honest failure.** A full IEEE registry is tens of thousands of prefixes and
  does not belong in flash; a curated table plus the card plus "unknown, and the table is short" is the honest shape,
  and it is the survey's own broken case.
- **Capacity, counted.** The AP table fills in a dense airspace exactly as the storm table does; the drops are counted
  and the page says so.
- **The record, not a second writer.** Posture flags are findings like any other; they go through the Q877 writer, so
  the coverage limit travels with them.
- **Nothing transmits.** The app reads beacons and probe responses it is allowed to see and never sends one; the launch
  declares no scope and takes HB_EFFECT_RADIO_RX only.

## Order of work

Study (this document) -> tests red first for the table, WPS, OUI and the channel counter -> the table changes -> the page
-> frames on five boards read -> set, device build, one push. The OUI file format, if it ships, gets a line here before
it is written.
