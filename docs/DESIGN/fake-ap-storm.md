# FAKE AP STORM (A3): study, plan, review

Register row for the work: A3 from the survey's 5.2, next in its order after A1 (DEAUTH WATCH) and A2 (ROGUE AP),
both now closed. Why it is next and not A4: A3 is the smallest of the "build today" items, it reads the same beacon
table A2 already fills, and it needs no radio work A2 has not already done. A4 (NEIGHBOURHOOD) is the larger job the
survey itself calls the least differentiated.

## Study: what the survey asks for

Section 5.2, A3. Job 4, "the Wi-Fi list is full of nonsense". Detects a burst of new BSSIDs in a short window, scored
on the locally-administered bit: a storm built by an ESP32 spammer uses randomised local MACs, while a dense
neighbourhood uses burned-in global ones. Reports distinct SSIDs, distinct BSSIDs and the local-address ratio, so a
person can see why it fired. Working example: "41 new BSSIDs in 15 s, 93% local addresses, 38 of them carrying the same
SSID pattern". Broken: channel hopping too slow to catch the burst, DEGRADED with the dwell time shown. Absent: a
genuine dense airspace over the count threshold with global MACs is reported as "unusually dense", not as an attack.
Protocol basis: 802.11 beacon frames and the IEEE MAC structure, bit 1 of the first octet marking a locally
administered address. Bruce difference: Bruce has beacon spam as an attack and a spectrum view, and no storm detector.

## Understanding: what the tree already has

- `hb_detect.c` keeps `ssid_ev_t s_ssid[MAX_SSID]` (64 entries) keyed on (SSID, BSSID), used by the twin rules R4a-R4d
  and by the baseline check. A2's page reads findings through `hb_findings_latest`.
- Rules are enumerated in `hb_detect.h` (`HB_RULE_*`), named in `hb_rule_name` and given a sentence in
  `hb_rule_sentence`; `test_findings` ratchets the rule count by name, so a new rule is visible in a diff of that count.
- The page shape A2 built is the one to copy: state word in the head, verdict in the reserved band above the body
  (now held by `band-drawn`), fact rows in the body, the coverage line in the band on every state, and an evidence row
  through the unsealed-record writer.
- `hb_app_band` is Q13's band for the mission pages; the sheet pages reserve a row and draw their own label.

What the survey's scoring needs that the tree does not have: a table of distinct BSSIDs with the time each was first
seen, and the local bit of each address. The existing table is keyed on (SSID, BSSID) and capped at 64, so it cannot
answer "how many new addresses in the last 15 s" without conflating an address that changes its SSID with two addresses.

## Plan

1. New table `bssid_ev_t s_bssid[MAX_BSSID]` (128 entries) in `hb_detect.c`, keyed on BSSID alone, holding first_seen,
   last_seen, the local bit, and the SSID prefix it was first seen with. Separate from `s_ssid` on purpose: a storm must
   not evict the entries A2's twin evidence is read from, and the two tables answer different questions.
2. New rule `HB_RULE_STORM` (R6), fired by the beacon path when, over a 15 s window, at least 20 distinct BSSIDs were
   first seen AND at least half of them are locally administered. A second shape, `HB_RULE_STORM_DENSE`, fires at the
   same count when the local ratio is below half: "unusually dense", never an attack word.
3. The finding carries: new BSSID count, distinct SSID count, local ratio, and the largest group of addresses sharing an
   SSID prefix (the survey's "38 of them carrying the same SSID pattern"), computed with a prefix of 8 characters.
4. Page `app_storm.c`, 19th app: state word QUIET / DENSE / STORM / DEGRADED, verdict in the reserved band, rows for
   New BSSIDs, Distinct SSIDs, Local addresses, Same pattern, Window, and the dwell; coverage line "2.4 GHz only: a
   storm on 5 GHz is invisible to this board" in the band on every state; evidence row written when a storm starts,
   through the same writer as A1 and A2, unsealed and saying so when unprovisioned.
5. Tests: `test_storm` suite for the rule (window edges, local bit, dedupe, table-full accounting), a red-first case in
   the sweep for the page's band and rows, and the frames on five boards.

## Critical review of this plan, and what changed

- **The table fills in a real storm.** A beacon spammer emits hundreds of addresses; 128 entries is a cap the app can
  reach in under a minute. If it fills, "new BSSIDs" silently undercounts. Fix: count the drops in the table and put
  the count on the page and in the finding ("table full: 63 addresses not counted"), because a number that stops
  counting without saying so is the defect this project keeps finding.
- **The local bit is not proof.** Mesh nodes, repeaters and some phones' hotspots use local addresses. That is why the
  survey asks for a ratio and not a verdict, and why the row is a ratio with a count, never a claim about one address.
- **Channel hopping bounds the count.** The receiver sees one channel at a time, so the same airspace yields different
  counts at different dwell times. The dwell belongs on the page, and the state is DEGRADED when the dwell is too slow
  for the window, as the survey says. A count with no dwell is a number that cannot be compared to the next one.
- **Two rules, not one, or the dense case becomes a lie.** A dense neighbourhood over 20 new addresses must not read as
  an attack; that is the survey's own absent case, and it is a separate rule with its own sentence.
- **Prefix grouping needs a floor.** "Same pattern" over two addresses means nothing; the row is drawn only when the
  largest group is at least three, and says the group size, not a percentage.
- **Reuse, not a new radio path.** The table is filled from the same beacon path A2 uses, so a board that cannot enter
  promiscuous mode fails once, in the same place, with the same banner.
- **Not in this app:** any transmission, any name list, any deauthentication. The app counts beacons and says what it
  counted. The offence stays removed.

## Order of work

Study (this document) -> tests written red first for R6 and its two shapes -> the rule -> the page -> frames on five
boards -> the band and the rows read -> set and device build -> one push.
