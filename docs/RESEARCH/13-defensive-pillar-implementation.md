# 13 - The defensive pillar at implementation depth

File 08 set the physics, the claims ladder and the first rule set. This file is the implementation layer: the arithmetic of what one radio can observe, the rules with their parameters and their false positive sources, the parser contract, and the evidence package at the level where a third party can rely on it.

Where a number is ours rather than a standard's it is marked `[inferred]` and must be calibrated on real captures before release. Where the arithmetic is derived here, the derivation is shown so it can be checked.

---

## 13.1 What one radio can observe, as arithmetic

### The Wi-Fi budget

A single receiver is on one channel at a time. With `n` channels, a dwell of `D` seconds each, the cycle is `C = n x D`, and the fraction of time spent watching any one channel is `D / C`.

A burst of length `L` that starts at a random moment is caught with probability `min(1, (L + D) / C)`, because the burst is caught if it overlaps one of our dwells.

`[inferred]` Using 13 channels in the 2.4 GHz band (ETSI; FCC deployments use 11, and the plan must be configurable):

| Dwell | Cycle, 13 ch | Cycle, 3 ch (1, 6, 11) | Caught: 0.5 s burst, 13 ch | Caught: 1 s burst, 13 ch | Caught: 10 s burst, 13 ch |
| --- | --- | --- | --- | --- | --- |
| 200 ms | 2.6 s | 0.6 s | 27% | 46% | 100% |
| 400 ms | 5.2 s | 1.2 s | 17% | 27% | 100% |
| 1000 ms | 13.0 s | 3.0 s | 12% | 15% | 85% |

Read the table as the product's honesty constraint. A one-second deauth burst on an unmonitored 13-channel plan is missed about three times in four. That is not a bug to be fixed by better software. It is why the coverage line on screen matters more than the alert.

Two derived rules:

- **Beacon visibility.** A beacon interval of 102.4 ms is the 802.11 default. To see three beacons from one BSSID in one visit, the dwell must be at least about 307 ms. A 200 ms dwell cannot guarantee three beacons, so any rule that needs three beacons must set dwell to 400 ms or use two visits.
- **Targeted mode.** When the user names a BSSID or channel, dwell on that channel and accept that the rest of the band is unmonitored. The screen must say so, in the same words as the coverage line.

### The BLE budget

BLE advertising happens on three channels, and an observer that scans with a window equal to its interval sees all three continuously. Duty cycle is `window / interval`. A device advertising every 100 ms will be seen within a second or so; one advertising every 10 s may not be seen at all in a short window.

`[inferred]` The interaction that matters: with Wi-Fi monitoring running, coexistence time-slices the same radio, so the effective BLE duty is roughly halved or worse, and the honest statement on screen is "BLE coverage reduced while Wi-Fi monitoring is active". The exact factor is a bench measurement, not a document.

### What the budget does not cover

- 5 GHz, unless an external adapter is fitted and named on screen.
- Any channel not in the plan.
- Frames lost while our own callback is busy, which is why the callback writes to a bounded queue and does nothing else.
- Content. We see headers, addresses and timing.

---

## 13.2 The rule set, with parameters and false positives

`[inferred]` These thresholds are starting points. Each row names the false positive source that will actually produce the alert, because a rule without that is a rule that will be turned off in week two.

| Rule | Condition | What it is evidence of | Expected false positive | Confidence ceiling |
| --- | --- | --- | --- | --- |
| W1 deauth burst | More than 10 deauth or disassoc frames for one BSSID within 10 s | Something is disconnecting clients in bulk | AP reboot, firmware update, radio reset | Low alone |
| W2 fan-out | One BSSID deauthing more than 5 distinct client addresses within 30 s | Bulk disconnection, not a single bad client | AP restart, channel change | Low alone |
| W3 reason code | Majority of a burst carries reason 7 (class 3 frame from nonassociated station) | Spoofed floods, which rarely bother to match state | Buggy clients | Medium with W1 |
| W4 source mismatch | Deauth claims a BSSID not seen for that SSID in our known list | Possible spoofing | We have not seen the real AP yet | Low alone |
| W5 sequence anomaly | Deauth sequence numbers do not continue the AP's beacon sequence | A spoofer that does not maintain counters | APs with per-class counters | Medium with W1 |
| W6 timing regularity | Inter-frame spacing nearly constant (for example 100 ms plus or minus 2 ms) | A tool with a fixed timer | Nothing common | Medium with W1 |
| W7 unknown BSSID for known SSID | Same SSID, BSSID not in the known list | A new access point for that SSID, which is a fact | New legitimate AP, mesh node | High as a fact, low as a threat |
| W8 security downgrade | Known SSID now seen with weaker security (WPA3 to WPA2 or open) | Possible twin or misconfiguration | AP replaced, guest network changed | High as a fact |
| W9 PMF regression | Known SSID previously advertised PMF, now does not | Possible twin or downgrade | Firmware change | High as a fact |
| W10 OUI or IE mismatch | Same SSID, BSSID OUI differs from the known set, or vendor IEs differ | Possible twin | Virtual BSSIDs, mesh, vendor firmware change | Medium |
| B1 advertiser name collision | Two different BLE addresses advertising the same name within the window | Possible impersonation of a device name | Any two identical products, which is common | Low |
| B2 advertisement interval anomaly | One advertiser with a fixed, machine-regular interval | A scripted advertiser rather than a product | Some products do this legitimately | Low |
| B3 address churn | One name seen with many addresses in a short window | Either randomisation or spoofing; usually randomisation | Every modern phone | Not usable as a rule; report as context |

**Combination policy.** A single rule produces at most "low". Two independent rules that share no input produce "medium". Only a fact rule (W7, W8, W9) can be printed as a fact, and facts are printed without a threat word. The word "consistent with" is mandatory at medium and above. This is file 08's ladder applied mechanically, and it is the part an implementer can unit-test.

**Aggregation.** Alerts are grouped by BSSID and pattern, never per frame. A hundred frames are one finding.

---

## 13.3 The parser contract

The parser is the part that turns bytes into the fields the rules use, and it is the part that a malicious frame attacks. It takes a length and a pointer, writes into a fixed struct, and returns a status. No allocations. No variable-length arrays sized by a field. Every length field is checked against the remaining buffer before use.

Fields required per frame class:

| Frame class | Fields the rules need |
| --- | --- |
| Beacon, probe response | BSSID, SSID, channel, RSN capabilities (including MFPC and MFPR), vendor IEs (hashed, not interpreted), beacon interval, capability info, timestamp, sequence number, RSSI |
| Probe request | Transmitter address, SSID if present, information elements hash |
| Deauth, disassoc | Destination, BSSID, reason code, sequence number, timestamp, RSSI |
| Action | Category, action code, addresses, sequence number |
| Data (headers only) | Addresses, sequence number, QoS control, whether the protected bit is set |
| BLE advertisement | Address and address type, payload type, name, service UUIDs, transmit power if present, RSSI |

Requirements on the parser, testable in CI: fuzz with random and mutated frames at 10 million executions with zero crashes; every field access bounded; the parser must reject truncated frames with a status rather than reading past the end; and a regression corpus built from the Flipper NFC overflow ([#4485](https://github.com/flipperdevices/flipperzero-firmware/issues/4485)) pattern, where a length field in the input sized a stack buffer before any check.

---

## 13.4 The evidence package at the level a third party can rely on

File 08 lists the components. This is what makes each one defensible, and what makes it worthless.

A record is defensible when it has five properties, each with a mechanism:

| Property | What it means | Mechanism |
| --- | --- | --- |
| Integrity | Nobody changed it after the fact | SHA-256 per file, a hash chain across files, and the chain head recorded somewhere the device does not control |
| Continuity | Nobody swapped, inserted or removed part of it | Sequence numbers in the chain, plus a custody record with timestamps and handlers, in the form RFC 3227 describes ([RFC 3227](https://www.rfc-editor.org/rfc/rfc3227)) |
| Time discipline | The timeline can be aligned with other systems | UTC source named (NTP, GPS, manual), offset and uncertainty recorded, monotonic tick and boot id stored, and the field that says whether the clock was ever disciplined |
| Completeness and coverage | The reader knows what was and was not observed | The monitoring plan (channels, dwell, cycle, gaps, interruptions) in the package, and the coverage sentence on the finding itself |
| Reproducibility | Another analyst can re-derive the finding | Firmware hash, rule set version and thresholds, parser version, radio module id, antenna profile, calibration id, and the method statement |

The process side follows NIST SP 800-86 for the collection, examination, analysis and reporting sequence ([SP 800-86](https://csrc.nist.gov/pubs/sp/800/86/final)), and RFC 3227 for the collection discipline: capture volatile data first, do not alter the original, record what you did and when.

**Third-party time.** A device clock is not evidence of when something happened; it is evidence of what the device believed. The only way to bind a record to an external timeline is a third-party attestation, and the standard mechanism is a timestamp from a Time-Stamp Authority per RFC 3161 ([RFC 3161](https://www.rfc-editor.org/rfc/rfc3161)). That requires network access at export time. When there is none, the honest alternative is: export the chain head to the customer's own log system or a second device at the time of capture, and say in the method statement that the time is device time with a stated offset. Do not describe an unanchored record as timestamped.

**What makes a package worthless.** File 08 lists the obvious ones. Three more that are specific to implementation:

- A hash chain whose head is stored on the same device as the chain. It proves nothing against the person holding the device.
- A rule set that cannot be reconstructed: "the tool flagged it" with no version, no thresholds, no parser version.
- A finding whose coverage is unknown, because a negative result and an unmonitored channel look identical.

**The method statement is the deliverable.** One page, generated from the package, not typed by hand: what was monitored, how, for how long, with what radio and calibration, which channels were and were not visited, which time source was used, which rules were in force, and what the tool cannot see. A customer who forwards that page and the capture can survive a challenge. A customer who forwards a screenshot cannot.

---

## 13.5 What the defensive pillar must refuse to claim

| Claim | Why not |
| --- | --- |
| "The attacker was at this location" | RSSI is not ranging. Signal strength depends on antenna orientation, body absorption and transmit power. |
| "Device X is this person's phone" | Addresses are randomised by design (Vanhoef et al., [AsiaCCS 2016](https://papers.mathyvanhoef.com/asiaccs2016.pdf)) and shared by many devices. |
| "You were deauthenticated by an attacker" | The source address is a field anyone can write. |
| "No attack was detected" | Only meaningful with the coverage line: on which channels, for how long, with what loss. |
| "The capture proves the network was compromised" | A capture shows frames. Compromise is a conclusion about systems, most of which we cannot see. |
| "Our honeytoken will catch the intruder" | Honeytokens can be fingerprinted and avoided (file 11, SIN 2020). They catch the careless and the automated. |
| "PMF networks are protected, so nothing to report" | They are protected against one class of frame injection. Everything else on the list still applies. |

One line to carry into the UI review: every screen that can show an alert must also be able to show what was not watched. If the second screen does not exist, the first one is an overclaim by construction.
