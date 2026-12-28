# Finding records: the writer A1, A2 and A3 were documented as having (Q877)

## Study

Both defence documents make the same claim. `deauth-watch.md`: "One row per finding, written when the finding starts
rather than every frame". `rogue-ap.md`: "One row per finding, written when the finding starts rather than every frame:
the two addresses, the SSID, the field that differed with both values, the channel, and the window it was seen in. It
goes through the same writer as A1's, so an unprovisioned device writes it unsealed and says so (Q13)."

No detector writes one. `hb_evidence_write()` lives in `core/hb_evidence.c` and is called from `app_mission.c`,
`app_terminal.c`, `core/hb_app.c` and `core/hb_effect.c`. `app_deauth.c`, `app_rogueap.c` and `app_storm.c` call none of
them, and neither does `hb_findings.c`. So the two documents describe a file that is not there.

The layer underneath exists and was built for this: `docs/DESIGN/unsealed-records.md` and the seal kind, the NOT SEALED
band on the mission page, and the chain that makes a written record checkable. A device that shows a verdict and keeps
no record of it is the one state worse than not having designed the record at all.

## Understanding

- Findings arrive through `hb_findings_add()` from the detector, which is fed from the Wi-Fi callback: no allocation, no
  logging, no flash write there, and that rule is what keeps the receiver from stalling mid-frame.
- The ring in `hb_findings` keeps the newest findings with a sequence, so a writer can tell which ones it has already
  written without a second table.
- What a record has to carry, per rule: the rule name (`hb_rule_name`), the reading (count, window, channel, the
  addresses or the SSID), and the coverage limit that applies to that rule - 2.4 GHz only for the twin and the storm,
  the listened channel for deauth - because a record that says "nothing found" without its coverage is a claim wider
  than the measurement.
- The seal state comes from the device's own trust state, not from the app: unprovisioned writes unsealed and says so.

## Plan

1. New `core/hb_finding_record.c` with one entry point, `hb_finding_record_drain()`, called from the defence pages'
   poll (once a second, on the UI thread, never from the radio callback).
2. It walks the findings ring from the last written sequence, formats one line per finding - time, rule name, reading,
   window, channel, coverage - and calls `hb_evidence_write()` with the file `findings-<yyyymmdd>.txt`.
3. The unsealed case is the writer's own: it returns what it wrote, and the page says "records are unsealed: no key yet"
   in the band of the state that has findings, the way the mission page does.
4. A per-drain cap (8 records) so a storm that fires many rules in one window cannot stall the UI thread.
5. Tests red first: a suite that feeds a finding, drains, and asserts the record carries the rule name, the reading and
   the coverage sentence; a case for the cap; a case that a drained finding is not written twice.

## Critical review

- **Not from the radio task.** A flash write in the callback stalls the receiver and drops frames - the one thing a
  detector cannot do. Draining on the UI poll costs at most a second of delay on a finding, which is nothing next to
  losing the frames that follow it.
- **Once, not every frame.** The ring's sequence is the dedupe key; a table of written ids would be a second answer to
  the same question.
- **The coverage line belongs in the record, not only on the page.** A record read a week later has no page to explain
  that the board cannot hear 5 GHz, so the record says it.
- **The cap is a bound, not a filter.** Reaching it is reported, not silent: the page says how many are waiting, and the
  next drain writes them.
- **The docs are corrected with the code.** If what ships differs from the two paragraphs quoted above - the file name,
  the moment of writing, the fields - the paragraphs change in the same commit, because the claim and the tree are the
  same object here.

## Order of work

Study (this document) -> tests red first -> the writer -> the three pages' drain call and their band sentence -> a
record read back from a rendered run -> set, device build, one push. Q877 closes when the record exists and the two
documents name what ships.
