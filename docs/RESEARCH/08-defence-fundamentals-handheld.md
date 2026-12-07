# 8. Defence fundamentals that transfer to a handheld radio

What a defender can actually conclude from one radio in a pocket, what the evidence is worth, and where each method fails. This is the reference for the defensive pillar and for the wording on screen.

Sources for the standards side: NIST SP 800-153 for WLAN security monitoring in an organisation ([csrc.nist.gov/pubs/sp/800/153/final](https://csrc.nist.gov/pubs/sp/800/153/final)), IEEE 802.11w for protected management frames ([IEEE 802.11w-2009](https://standards.ieee.org/ieee/1036/3736/)), the WPA3 specification for PMF being required ([WPA3 v4.0](https://www.wi-fi.org/system/files/WPA3%20Specification%20v4.0.pdf)), NIST SP 800-86 and RFC 3227 for evidence handling ([SP 800-86](https://csrc.nist.gov/pubs/sp/800/86/final), [RFC 3227](https://www.rfc-editor.org/rfc/rfc3227)), and a 2021 paper on deauthentication detection that documents why the existing methods are not enough ([Karazin University, 2021](https://periodicals.karazin.ua/mia/en/article/download/17803/16352/34959)).

Numbers that are ours rather than a standard's are marked `[inferred]` and need calibration on real captures before we ship them.

---

## 8.1 The physics, stated once

Everything in this file follows from five facts about a single radio.

1. **One channel at a time.** A receiver tuned to channel 6 does not hear channel 1. Time spent elsewhere is time not spent here, and a monitoring plan that claims full coverage from one radio is lying.
2. **Dwell time is a trade.** Longer dwell catches more of one channel and less of all the others. A 400 ms dwell across 11 channels is a 4.4 s cycle, so a burst that lasts one second can be missed entirely. `[inferred]` Our default should be configurable and always printed.
3. **Management frames are readable.** Beacons, probe requests and responses, authentication, association, deauthentication, disassociation and action frames are visible in the clear unless protected management frames are in use.
4. **Data payloads are not.** We see addresses, sequence numbers, and timing. We do not see content, and we never claim to.
5. **The hardware sets the band.** The ESP32-S3 is 2.4 GHz 802.11 b/g/n plus BLE 5 ([Espressif](https://www.espressif.com/en/products/socs/esp32-s3)). 5 GHz needs an external adapter, and the UI must show which radio produced each observation.

A sixth fact that matters for honesty: **frames can be forged trivially.** Every conclusion about who sent something is an inference, not an observation.

---

## 8.2 Deauthentication detection

### What the frames are

A deauthentication frame carries a reason code and two addresses (destination and BSSID). It is a management frame, and before 802.11w it was unauthenticated, so anyone can send one claiming to be the AP. The classic attack is a spoofed deauth to a client, or a broadcast deauth for a BSSID, and the client reconnects, often to the attacker's twin.

### What protection changes

802.11w adds protection for unicast management frames including deauthentication and disassociation ([IEEE 802.11w-2009](https://standards.ieee.org/ieee/1036/3736/)). WPA3 requires PMF: the AP sets both MFPC and MFPR in the BSS ([WPA3 spec](https://www.wi-fi.org/system/files/WPA3%20Specification%20v4.0.pdf)).

Two consequences for us:

- **On a PMF network, the attack mostly stops working.** So the defensive claim "we detect deauth attacks" is really "we detect them on networks that do not use PMF", which is a smaller and more honest claim.
- **On a PMF network, our detector has nothing to see.** That is a false negative built into the technology, not a bug in our rules.

### Detection rules that survive contact with reality

`[inferred]` Starting rule set, to be calibrated:

| Rule | Condition | Rationale | Expected false positive source |
| --- | --- | --- | --- |
| R1 burst | More than 10 deauth/disassoc frames for one BSSID within 10 s | Normal networks produce single digits per hour | AP reboot, firmware update, radio reset |
| R2 fan-out | One BSSID deauthing more than 5 distinct client addresses within 30 s | A real AP rarely disconnects many clients at once unless it is going down | AP restart, channel change with DFS |
| R3 reason code | Majority of frames carry reason 7 ("class 3 frame received from nonassociated station") | Common in spoofed floods, rare in normal operation | Buggy clients |
| R4 source mismatch | Frames claim a BSSID that is not in our known-AP list for that SSID | Spoofing often uses the SSID's BSSID without matching the real one | We have not seen the real AP yet |
| R5 sequence anomaly | Sequence numbers in the deauth stream do not continue the AP's beacon sequence | A spoofer does not maintain the AP's counters | Some APs use separate counters per frame class |
| R6 timing pattern | Regular inter-frame spacing (for example exactly 100 ms) | Tools use fixed timers; humans and APs do not | Nothing common |

Report confidence as a function of how many rules fired, and never let R1 alone produce "high".

### The evidence to keep

Per event: raw frame bytes, channel, RSSI, hardware timestamp, our own monotonic counter, the source and destination addresses as they appear (not as we interpret them), the rule set that fired with its parameters, and the monitoring plan in force (channels, dwell, gaps).

### What we may say, and what we may not

- May: "Between 12:04:11 and 12:04:21 UTC, 47 deauthentication frames were observed for BSSID aa:bb:cc:dd:ee:ff on channel 6, 41 of them with reason code 7. The pattern is consistent with a spoofed disassociation attempt."
- May not: "You were deauthenticated by an attacker", "the attacker was at this location", "the device at this address did it".
- The reason: the source address is a field in a frame anyone can write. Our observation is about bytes on the air, not about authorship.

### Failure modes

| Failure | Effect | Mitigation |
| --- | --- | --- |
| Monitoring the wrong channel | Nothing seen | Print the monitoring plan; default to a channel-hopping plan and say which channels were visited |
| Dwell too short | Bursts fall between visits | Longer dwell on the channel of interest when the user names a target |
| PMF in use | Nothing to see | Say it: "PMF is enabled on this network; deauth floods are not observable" |
| AP reboot | R1 and R2 both fire | Require R5 or R6 for medium confidence, and check whether the AP's beacon disappeared |
| Roaming storm | Many disassoc frames | Distinguish disassoc (reason 8, class 3) from deauth where possible; a client roaming usually shows a new association within seconds |
| Clock unset | Timestamps meaningless | `time_source` field; refuse to call a report "evidentiary" without a disciplined time source |

---

## 8.3 Rogue access points and twins

### What is detectable

| Signal | Strength | Caveat |
| --- | --- | --- |
| Same SSID, BSSID not in the known list | Medium | Requires a known list; a new legitimate AP trips it |
| Security downgrade (known WPA3, seen WPA2 or open) | Strong | Requires the known list to be current |
| PMF present on the known AP, absent on the candidate | Strong | Only visible if we can read the RSN capabilities of both |
| Vendor IE or beacon interval mismatch | Medium | Vendors change firmware; mesh nodes differ legitimately |
| Different OUI for the BSSID | Medium | Virtual BSSIDs and some mesh systems use odd OUIs |
| RSSI discontinuity (same SSID, wildly different signal in a short window) | Weak | A user walking past two APs looks the same |
| Simultaneous same-SSID BSSIDs on one channel | Medium | Normal in enterprise deployments with multiple APs |

### What is not detectable

- A twin on a channel we did not visit.
- A twin that clones BSSID, security settings, and vendor IEs exactly. At that point the only reliable signal is out of band, such as the network owner's controller list.
- Intent. A second AP with the same SSID is a fact; whether it is hostile is a judgement.

### The conclusion we are allowed to draw

"A second BSSID advertising SSID 'Corp-Guest' was observed on channel 11 with WPA2-PSK, while the BSSIDs previously observed for that SSID used WPA3 with PMF. This is consistent with an impersonation attempt. It is not proof; confirm with the network owner."

That sentence is worth more to a defender than a red banner, because it tells them what to do next.

---

## 8.4 What passive-only monitoring can conclude

The ladder, from strongest to weakest. Every claim the product makes must sit on one rung and name it.

| Rung | Claim type | Example | Requires |
| --- | --- | --- | --- |
| 1 | Observation | "These bytes were received on channel 6 at 12:04:11.238 with RSSI -61" | Raw capture, hardware timestamp, channel, monitoring plan |
| 2 | Classification | "This frame is a deauthentication frame with reason 7" | A correct parser (and a fuzz-tested one) |
| 3 | Pattern | "47 such frames in 10 s, fanning out to 12 client addresses" | The rule set and its parameters |
| 4 | Inference | "This pattern is consistent with a spoofed disassociation attempt" | Rungs 1 to 3 plus an explicit statement of the assumption |
| 5 | Attribution | "Device X did it" | Not available to us. Ever |

The practical rule for the UI: **rungs 1 to 3 are printed as facts, rung 4 is printed with the word "consistent with", and rung 5 is never printed.**

---

## 8.5 The evidence package a defender can hand over

What makes a capture useful to someone else is not the pcap. It is the pcap plus everything needed to know what it does and does not cover.

| Component | Content | Why |
| --- | --- | --- |
| Capture file | pcap or pcapng with radiotap headers (channel, RSSI, hardware timestamp) | The frame bytes and the physical context ([pcapng draft](https://datatracker.ietf.org/doc/html/draft-ietf-opsawg-pcapng-06)) |
| Hashes | SHA-256 per file, plus the case chain head | Alteration detection (`05-...` section 5.8) |
| Device metadata | Serial, firmware version and hash, radio module id, antenna profile, calibration id | Reproducibility and attribution to the tool |
| Time record | UTC time, monotonic ticks, boot id, time source, whether the clock was disciplined | Without this, the timeline is a guess |
| Monitoring plan | Channels visited, dwell per channel, total duration, gaps, interruptions | Turns "we saw nothing" into "we did not look there" |
| Method statement | One page: what was monitored, how, for how long, what the tool cannot see | The single most useful document in the package |
| Custody record | Who held the device, when, and what they did to the files | RFC 3227's chain of custody, in machine-readable form |

A method statement template:

> Captured with Qareen serial HB-000123, firmware 1.4.2 (sha256 ...), on 2026-12-07 from 12:00 to 12:30 UTC. Radio: ESP32-S3 internal, 2.4 GHz, antenna profile INT-2.4-A, calibrated 2026-11-02. Monitoring plan: channels 1, 6, 11, 400 ms dwell, cycle 4.4 s. Channels 2 to 5, 7 to 10 and 12 to 14 were not monitored. 5 GHz was not monitored (no adapter fitted). Frames are unencrypted management and control frames plus data frame headers; payloads were not decrypted. Clock discipline: NTP at 11:58 UTC, offset 0.03 s.

That paragraph is what stops a defence lawyer, or a sceptical manager, from dismantling the finding.

### What weakens a package to the point of uselessness

- Screenshots instead of captures.
- No channel or dwell record, so "nothing seen" is uninterpretable.
- Clock never set, so the timeline cannot be aligned with anything else.
- Frames re-encoded or trimmed by an export path (a bug class worth testing explicitly).
- No hash, or a hash stored next to the file it protects.

---

## 8.6 Failure modes of the defensive pillar, as a whole

| Failure | What it looks like | Design response |
| --- | --- | --- |
| Overclaiming | "Attack detected" banner on weak evidence | Confidence labels tied to rules; "consistent with" wording |
| Silent blindness | No alerts because PMF is on or the channel was not monitored | A coverage line on every screen: what was watched, what was not |
| Alert fatigue | Hundreds of low-confidence alerts | Aggregate by BSSID and pattern, not per frame |
| Evidence that cannot be exported | Findings trapped on the device | One-click export with the full package above |
| Battery and thermal cost | Monitoring drains the device in an hour | Explicit monitoring budgets, and a visible estimate |
| Legal exposure | Monitoring networks the user has no authority over | Consent gate, country profile, and a plain-language warning before passive monitoring of any network that is not the user's own |

On that last row: NIST SP 800-153 is written for an organisation monitoring its own WLAN, which is the model to keep in mind. A handheld device makes it easy to monitor someone else's network, and the product should make the user state which case they are in before it starts.

---

## 8.7 The minimum rule set to implement first

`[inferred]` Ship these five before anything more ambitious. Each one has a clear evidence product and a clear failure mode, which is the test for whether a detection belongs in a v1.

1. **Deauth burst with fan-out** (R1 + R2), reported as "consistent with".
2. **Security downgrade for a known SSID** (WPA3 to WPA2/open, PMF lost), reported as "possible twin".
3. **Unknown BSSID for a known SSID**, reported as "new AP for this SSID", which is a fact and needs no inference.
4. **PMF and WPS status per BSSID**, reported as facts, because these are the two pieces of information a defender can act on immediately.
5. **Coverage report**, always: channels visited, dwell, duration, gaps. This is the detection that makes every other detection interpretable.
