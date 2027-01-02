# A8 DRONE WATCH: study, plan, critical review

Section 5.2, A8. Job 1 and job 4: "is that thing over my house broadcasting an ID?" The survey's shape: ASTM F3411
Remote ID, over BLE extended advertising (service data 0xFFFA) and over Wi-Fi (a vendor element in the beacon), decoding
the drone's ID, its position, its altitude and, when it is broadcast, the operator's position. A distance and a bearing
estimate from successive RSSI readings, labelled as an estimate. Working: a decoded row - "drone, ID, 118 m, operator
position broadcast". Broken: a partially received frame draws "advert seen, message incomplete" rather than being
dropped. Absent: drones that do not broadcast Remote ID, and any Remote ID on a band this receiver does not dwell on -
both invisible, and the page says so.

## What the tree has, measured on 2027-01-02 at 6d0c63d2

- **The radio, leased, with the frames in hand.** `hb_hal_wifi_promiscuous(owner, on, cb)` delivers the whole frame
  with its RSSI and its channel, and `hb_hal_radio_acquire(..., HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, ...)` is the pair
  A7 takes in `app_surv.c`. Nothing in that path transmits.
- **The advertisement, parsed.** `hb_ble_adv.h` gives the local name, the company identifier, the 16-bit service UUIDs
  and Apple's type octet. A service-data element (`AD_SERVICE_DATA16`, 0x16) is recognised - its 16-bit UUID lands in
  `services[]` - so a Remote ID advertisement's 0xFFFA is *seen* as a service UUID today.
- **Confidence, as a type.** `hb_conf_t` is `NONE, LOW, MEDIUM, HIGH` and the defence pages draw it.
- **Rules, one per detector.** `hb_detect.h` carries `HB_RULE_TRACKER` (A6) and `HB_RULE_SURVEILLANCE` (A7); a drone
  rule joins them in the same shape.
- **A registered page and the gate that reads it.** `apps_registry.c` registers each app and the app-list gate requires
  every enumerating file to ask `hb_caps_app_available()`. A8 adds a registration, not a new mechanism.
- **Every board is ESP32-S3.** `sdkconfig.defaults` sets `CONFIG_IDF_TARGET="esp32s3"` and every board fragment builds
  on it, so the chip under all six boards is BLE 5 capable - which is the hardware question extended advertising asks.

## What the tree does not have, measured

- **No Remote ID code of any kind.** No 0xFFFA, no F3411, no "remote id", no drone table: measured by search over
  `components/` and `host/`, which returns one unrelated constant in vendored mbedtls.
- **Extended advertising is off.** `sdkconfig` and `sdkconfig.sim` both carry `# CONFIG_BT_NIMBLE_EXT_ADV is not set`,
  and `hb_hal_ble.c` handles `BLE_GAP_EVENT_DISC` with `struct ble_gap_disc_desc` and never `BLE_GAP_EVENT_EXT_DISC`.
  So the BLE transport of Remote ID is not merely undecoded here: the scan cannot report it at all.
- **No service-data payload.** `hb_ble_adv_t` has no field for the bytes after a service-data element's UUID. Even with
  extended advertising on, the F3411 pack would be dropped at the parser.
- **No RSSI-to-distance anywhere.** No path-loss model exists in the tree, so "118 m" has no basis today and cannot be
  presented as one. It has to be built with its assumption written down and drawn.
- **No IE walker for a beacon.** `app_surv.c` hands raw frames to `hb_detect_feed_raw()`, which reads the header fields
  the detector needs; nothing walks a beacon's vendor elements, which is where a Wi-Fi Remote ID message sits.

## The effect, decided

The page is a receiver and a decoder. It takes the radio through the monitor lease, decodes what it hears, and draws
rows; it transmits nothing, holds no target and offers no action. The one thing it records is a finding, through
`hb_findings_add()`, in the shape A6 and A7 already use.

## Plan, in the order the dependencies allow

1. **`core/hb_rid.{c,h}`: the message pack, decoded once, in core.** The F3411 pack is a sequence of messages, each
   with a type octet and a fixed length: Basic ID (0), Location/Vector (1), Authentication (2), Self-ID (3), System (4),
   Operator ID (5). The decoder fills a record - ID type, UAS ID, latitude, longitude, altitude, operator latitude and
   longitude when the message carries them - and reports `complete` false when the pack ends inside a message, which is
   the survey's "advert seen, message incomplete". Every field is read under a bound checked against the length
   actually received, the same rule `hb_ble_adv.c` follows, because these bytes are written by whoever is flying.
2. **The Wi-Fi transport.** `hb_rid_wifi_feed(frame, len, rssi, channel)` walks a beacon's information elements for the
   vendor element Remote ID uses (OUI FA:0B:BC, type 0x0D) and hands its payload to the decoder. This half needs no
   build change at all: the monitor already delivers the frame.
3. **The BLE transport, and what it costs.** `CONFIG_BT_NIMBLE_EXT_ADV=y` in `sdkconfig.defaults` and `sdkconfig.sim`,
   `BLE_GAP_EVENT_EXT_DISC` handled in `hb_hal_ble.c`, and a bounded service-data payload (32 bytes is more than one
   F3411 message needs) carried in `hb_ble_adv_t`. This is the only device-wide change in the unit: it turns on a
   stack feature for every board and costs RAM, so the device build's fit line is the instrument that says whether the
   smallest board still takes it.
4. **The page.** `app_drone.c`: the count first, one row per drone with its ID and its distance estimate, the operator
   position when it is broadcast, and the coverage line on every state. The states are the ones the survey names -
   a decoded row, the incomplete row, and the refusal when the radio cannot be taken - plus the empty state, which is
   the one that must not read as "no drone".
5. **The frames.** Populated (a decoded drone), empty (a sweep that heard no Remote ID), incomplete (a truncated pack),
   refused (the radio refused). Each with the words `check_populated.py` requires and a line in `scroll_pages.txt` if
   it scrolls.
6. **`HB_RULE_DRONE`**, recorded when a decoded pack carries an operator position, which is the fact that makes the
   finding worth a row in the record.

## Critical review

- **The build change is the risk, not the decoder.** Turning on extended advertising for every board is the one part
  of this unit that can break a board that is not the one in front of me. The device build and the fit line run before
  the push, and the smallest board is the one that decides.
- **A legacy-only reading must not be dressed as a BLE sweep.** With extended advertising on, legacy reports still
  arrive; a page that counted them as "Remote ID seen" would be claiming a transport it did not have. The page's
  coverage line says which transports it actually listened on.
- **Distance is an estimate and the page must say so on the same line as the number.** A path-loss model with a stated
  exponent is an estimate; the row says "~" and the sentence says what it assumes. A number in metres with no
  assumption is a measurement claim this receiver cannot make.
- **Bearing needs successive readings, and successive readings need the drone to keep transmitting.** One sighting is a
  row and not a bearing; the page says which it has.
- **A partially received pack is a state of the page, not a log line.** The survey is explicit: it draws
  "advert seen, message incomplete" rather than dropping the row, because a drone whose ID did not decode is exactly
  the one worth looking at.

## What ships, and what this document is not

The Wi-Fi half ships and the BLE half does not, and the page says so on every state rather than leaving a reader to
infer it from what it draws.

What landed (2027-01-02, one commit): `core/hb_rid.c` decodes an F3411 message pack at the standard's offsets and
reports `complete` false when a pack ends inside a message; `hb_rid_from_beacon()` walks a beacon's vendor element (221,
OUI FA-0B-BC, type 0x0D) to find it; `app_drone.c` draws a row per drone with its own ID, the ID type in the standard's
words, the operator position when the drone broadcasts one, and a distance marked as an estimate on the same line as the
number. `test_rid` covers the pack decoder and the beacon walk, every case fed through the walk the device uses. The frames, read as pixels on
t-deck: "1 drone(s) broadcasting an ID in 0 s, none of them located by this page" over "1596F3A2B7C94D01E5 / serial,
operator position broadcast, seen 1 time(s) / ~1 m", and the same drone with "serial, advert seen, message incomplete".

**The BLE half is not in this build, and the coverage row says exactly that:** "Remote ID, over Wi-Fi only; no BLE side
in this build". The three things it needs are measured above: the extended-advertising flag is off in both sdkconfig
files, the scan handles only legacy reports, and the advertisement parser keeps a service-data element's UUID but not
its payload. The flag is one line and it would compile on every board - and nothing on this machine can watch an
extended advertisement arrive, because no board is attached. A green device build over a flag nobody has seen work is
the same claim this project refuses one layer up, so it is a queue row (81) waiting on a board, not a change.

**What is absent and is not a row:** a drone that does not broadcast Remote ID, and one on a band this receiver does not
dwell on. Those are the feature's edge, stated in the page's own sentence, and no amount of work in this tree moves
them: they are what a receiver is.

## What the page must say it cannot see, in the page's own words

"Remote ID only - a drone that does not broadcast one is invisible here, and so is one on a band this receiver does
not dwell on. Distance is an estimate from signal strength, not a measurement. A drone that says nothing is answered
by looking up, not by this radio."
