# 7. Threat model for the three pillars as we ship them

The spec promises an offensive environment, a defensive centre, and a platform underneath both. This file is the claim register: for each capability, what it really achieves on this hardware, what it does not, what the screen must say, and how we prove it works.

The rule behind all of it: **the device must never claim more than it did.** Every row ends with a test that would fail if the claim were false.

Hardware baseline for the capability statements: ESP32-S3 is 2.4 GHz 802.11 b/g/n plus Bluetooth 5 LE, with no Bluetooth Classic ([Espressif product page](https://www.espressif.com/en/products/socs/esp32-s3)); the Pi 5 side has a Linux stack and optional external adapters. Anything that depends on 5 GHz, Bluetooth Classic, or simultaneous multi-channel reception is out of scope on the S3 and must be marked as such in the UI.

---

## 7.1 Pillar A: the offensive environment

### A1. Wi-Fi discovery and inventory

| | |
| --- | --- |
| What it does | Passive scan of beacon and probe response frames on the tuned channel, building an inventory: SSID, BSSID, channel, security, RSSI, vendor IE |
| Really achieves | An accurate list of what is transmitting on the channels we visited, with timestamps |
| Prerequisites | Radio in scan mode; a defined dwell per channel |
| Does not achieve | A complete picture. Channels not visited are invisible; hidden SSIDs appear as empty; clients are mostly invisible unless they probe |
| Screen must say | "Scanned channels 1, 6, 11 for 400 ms each. 23 networks. Channels 3, 4, 5, 7 to 10, 12 to 14 not scanned." |
| Test that proves it | Compare our inventory against a reference scan (Kismet or a second adapter) on the same channels in the same window; the set of BSSIDs must match |

### A2. Deauthentication as a test action

| | |
| --- | --- |
| What it does | Sends a deauthentication frame to a client, or broadcasts one for a BSSID |
| Really achieves | Disconnects a client **only when the network does not use protected management frames**. WPA3 requires PMF (MFPC and MFPR set in the BSS), so this fails there ([WPA3 spec v4.0](https://www.wi-fi.org/system/files/WPA3%20Specification%20v4.0.pdf)); 802.11w defines the protection ([IEEE 802.11w-2009](https://standards.ieee.org/ieee/1036/3736/)) |
| Prerequisites | Authorised target in scope; a lab or written authorisation; the frame is trivially attributable to a transmitter in the area |
| Does not achieve | Anything against a PMF network; anything durable, since the client reconnects; anything stealthy, since it is a radio emission anyone can see |
| Screen must say | "Target uses PMF: this action cannot work. Aborted before transmitting." and, when it does transmit, "Sent 5 deauth frames. Client reconnected after 2 s. Effect not persistent." |
| Test that proves it | Two networks, one PMF and one not; assert refusal on the first and measured disconnect on the second |

`[inferred]` This feature is a lab tool, not a field tool. Its value is proving a network's exposure, and the honest output is a measurement of that exposure, not "attack succeeded".

### A3. Beacon and probe flooding

| | |
| --- | --- |
| What it does | Transmits beacon frames with chosen SSIDs |
| Really achieves | Occupies the airtime and pollutes neighbour lists. In practice it is a denial-of-service toy with a high chance of interfering with people who did not consent |
| Prerequisites | None technically, which is the problem |
| Does not achieve | Anything a defender would call useful; it does not "test" a network in any meaningful sense |
| Screen must say | If we ship it at all: "This transmits continuously and will interfere with nearby devices. Lab use only. Duration limited to 30 s." |
| Test that proves it | A second receiver confirms the SSIDs in the frames, which is exactly the bug Marauder had when its beacons went out with empty SSIDs ([#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694)) |

**Decision (superseded 2026-12-07, D74): refused.** This line used to say "ship it behind the lab gate, off by default, with a hard duration cap, and print the interference warning". That was wrong for the reason deauthentication is refused: the interference lands on people who did not consent, and a scope that names one BSSID cannot bound it. A deauth frame is one frame at one target; a beacon, probe or association flood is continuous airtime that every device in range shares, and it is attributable to a transmitter that direction-finding can locate. The value in this row is the receive side, which is what file 13 W1 and W3 build.

### A4. Captive portal ("evil portal")

| | |
| --- | --- |
| What it does | Runs an access point with a fake portal page |
| Really achieves | Demonstrates that users will enter credentials into an unfamiliar portal. It collects credentials, which is the point of the attack |
| Does not achieve | Anything defensible. It is credential capture with extra steps |
| Screen must say | Nothing, because it is not shipped |
| Test that proves it | A test asserting the feature does not exist in a release build |

**Decision**: excluded. The spec already forbids credential collection (section 4.2), and this is the feature that makes the device illegal to carry in more places than any other. Marauder and Ghost ESP both ship variants; we do not.

### A5. Handshake and EAPOL capture

| | |
| --- | --- |
| What it does | Captures the four-way handshake frames when a client associates |
| Really achieves | A capture that can be attacked offline, on a GPU, later. The device itself does not crack anything |
| Prerequisites | Being on the right channel at the right moment; a client that (re)connects, which is why tools nudge with deauth |
| Does not achieve | A result on the device. Also nothing against WPA3-SAE without additional attacks that we are not implementing |
| Screen must say | "Captured 4 EAPOL frames for BSSID xx. Cracking is not performed on this device. Export the capture for offline analysis." |
| Test that proves it | Capture a known handshake in the lab, verify the pcap parses in Wireshark, and verify the frame count and BSSID |

Note that Marauder had to fix "preserve targeted EAPOL captures", which is the kind of bug that silently destroys the whole point of the feature ([#1696](https://github.com/justcallmekoko/ESP32Marauder/issues/1696)).

### A6. BLE discovery and analysis

| | |
| --- | --- |
| What it does | Scans advertisements and, where the hardware allows, connects and enumerates GATT |
| Really achieves | Inventory of advertising devices, RSSI trends, service UUIDs, and for connectable devices a GATT walk |
| Does not achieve | Passive decryption of encrypted characteristics, attribution of a device to a person, or range estimation better than "close/far" |
| Screen must say | "Addresses may be randomised and change every 15 minutes. This list is not a stable inventory." |
| Test that proves it | Compare against a known BLE peripheral with a fixed address and a rotating one |

### A7. Sub-GHz capture and replay

| | |
| --- | --- |
| What it does | Records OOK/2-FSK frames through a CC1101 and can retransmit them |
| Really achieves | Replay of **static** codes. Rolling-code systems defeat replay by design; the published attack on them needs jamming plus capture, which is RollJam ([Xaker coverage](https://xakep.ru/2015/08/07/rolljam/)) |
| Prerequisites | Correct frequency and modulation; an antenna that actually works at that band ([Habr measurements](https://habr.com/ru/articles/795253/)) |
| Does not achieve | Anything against a rolling code without jamming, which we will not implement; anything against encrypted remotes |
| Screen must say | "Captured frame is 66 bits, static (no counter observed). Replay will work once. If the receiver uses a rolling code, replay will fail." |
| Test that proves it | Two receivers: a fixed-code remote replays; a rolling-code remote (KeeLoq) does not, and the UI predicted which |

The frame-completeness rule from `04-lessons.md` L18 applies here: a truncated capture that silently fails to decode is how Bruce's users lost KeeLoq frames ([#3157](https://github.com/BruceDevices/firmware/issues/3157)).

### A8. NFC read, write, emulate

| | |
| --- | --- |
| What it does | ISO 14443A/B read and write through a PN532-class reader, and emulation for some card types |
| Really achieves | Reading most common tags; cloning MIFARE Classic because Crypto-1 is broken ([USENIX 2008](https://static.usenix.org/events/sec08/tech/full_papers/nohl/nohl_html/)); writing to magic cards |
| Prerequisites | A reader module; for emulation, a card type the firmware can emulate with correct timing (Unleashed had to fix emulation being 1.5 to 5 times too slow, [#1252](https://github.com/DarkFlippers/unleashed-firmware/issues/1252)) |
| Does not achieve | DESFire EV2/EV3 with proper key diversification `[inferred]`; any card whose keys we do not have; relay-resistant authentication |
| Screen must say | "This tag uses Crypto-1. Cloning works because the cipher is broken, not because this device is special." |
| Test that proves it | A known Crypto-1 tag clones and opens the reference reader; a DESFire EV3 tag reads UID only, and the UI says why |

### A9. IR and USB HID

| | |
| --- | --- |
| What it does | Records and replays IR; types scripted keystrokes over USB HID |
| Really achieves | Control of devices in line of sight; keystroke injection on a host that accepts the device |
| Does not achieve | Anything against a host with USB device control or a locked screen policy |
| Screen must say | For HID: "This will type into whatever window has focus on the connected computer." |
| Test that proves it | IR: capture and replay to a known receiver. HID: type into a text editor and diff the output |

### What the offensive pillar must never do

- Transmit on a frequency the country profile forbids, or at a power above it.
- Capture credentials, or emulate a service to collect them.
- Jam, in any form, including "hold the channel" behaviour that prevents a receiver from hearing its remote.
- Present an unverified action as a success. This is the single most common failure in the trackers: the call returned, therefore "done" (Marauder [#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694), [#1690](https://github.com/justcallmekoko/ESP32Marauder/issues/1690)).

---

## 7.2 Pillar B: the defensive centre, detect versus report

The distinction that matters: **detect** means we can say with evidence that a specific condition was observed. **Report** means we can show what we saw and let a human judge. Mixing them is how security products lose credibility.

| Detection | Can we detect? | What the evidence is | False positives | False negatives | UI label |
| --- | --- | --- | --- | --- | --- |
| Deauth/disassoc flood | Yes, rate-based | Frame count per second per BSSID, reason codes, RSSI, timestamps | AP reboot, client roaming, band steering, a legitimately busy AP | Attackers staying under the rate threshold; PMF-protected networks do not show the frames at all | "Observed: 42 deauth frames in 10 s from BSSID X. Likely disruption. Not proof of intent." |
| Rogue AP / evil twin | Partly | SSID seen with a BSSID not in the known list, security downgrade, vendor IE mismatch | A neighbour with the same SSID; a mesh node; a legitimate second AP | Any rogue AP on a channel we are not monitoring; a rogue AP that clones BSSID and security exactly | "Possible twin: SSID 'X' advertised by an unknown BSSID with WPA2 while the known AP uses WPA3." |
| Beacon anomalies | Yes, descriptive | Malformed IEs, absurd interval, unexpected country IE, SSID with control characters | Vendor-specific IEs that look odd but are valid | Anything well-formed | "Unusual beacon: interval 10 ms, SSID contains control characters." |
| WPS enabled | Yes | WPS IE in beacon/probe response | Old APs that leave it on by default | WPS disabled but PIN-protected | "WPS advertised." |
| PMF absent | Yes | MFPC/MFPR bits in the RSN capabilities | Nothing, it is a capability claim | AP claims PMF but does not enforce it | "PMF not advertised." |
| Hidden SSID | Yes | Beacon with zero-length SSID, probe responses that reveal it | Legitimately hidden networks | Networks that never answer probes | "SSID hidden in beacons." |
| Client inventory | Partly | Probe requests, data frames' addresses if visible | Randomised MACs | Sleeping clients, 5 GHz-only clients | "12 client addresses observed; 7 appear randomised." |
| BLE inventory and anomalies | Yes, descriptive | Advertisements, address type, RSSI, service UUIDs | Nothing much; it is a log | Non-advertising devices | "18 advertisers, 3 with rotating addresses." |
| USB device insertion | Yes, on the host side | Device descriptors, VID/PID, class | Legitimate new devices | Devices that enumerate identically to a known one | "Unknown HID device attached: VID xxxx PID yyyy." |
| Traffic analysis / protocol mix | Report only | Flow metadata we can see (if we can see it at all) | Misattribution of encrypted flows | Everything encrypted, everything on other channels | "Observed 340 frames in 60 s; payload not inspected." |
| "Attack in progress" | No | n/a | n/a | n/a | Never shown. We do not claim it |
| Attribution to a person or device owner | No | n/a | n/a | n/a | Never shown |

### Where the honest limits go on screen

Exact strings, because vagueness here is how products lie:

- On every wireless detection: "Passive observation on channel N only. Frames on other channels were not seen."
- On deauth alerts: "A deauthentication frame was observed. The source address in the frame can be forged; this is not proof of who sent it."
- On twin-AP alerts: "An SSID match is not proof of an attack. Confirm with the network owner."
- On any report: "This report describes what one radio observed. It is not a complete record of the RF environment."
- On the defensive dashboard, permanently: "Detection confidence: low / medium / high, based on the rules in docs/RESEARCH/08."

`[inferred]` The confidence labels should be computed from a documented rule set (frame counts, thresholds, baseline windows), not assigned by feel, so that two operators get the same answer from the same capture.

---

## 7.3 Pillar C: the platform, as a target

The device is also an attack surface. Its own threat model, briefly:

| Asset | Who attacks it | Entry point | Control |
| --- | --- | --- | --- |
| Case data | Device holder, thief | PIN, storage removal | PIN-derived key, XTS flash encryption, signed chain |
| Device identity key | Lab attacker | Physical | DS peripheral, per-device, revocable |
| Update path | Network attacker, compromised server | OTA, SD card | Signed manifest, anti-rollback, A/B |
| Plugin surface (Pi) | Malicious plugin | Plugin install | Process isolation, Landlock, seccomp, no device access |
| Management interface | Anyone on the same network | Wi-Fi AP, web UI | Off by default, per-device secret, fuzzed |
| Radio parsers | Anyone in radio range | NFC, BLE, Sub-GHz, Wi-Fi frames | Length caps, fuzzing, no VLAs |
| Evidence integrity | Operator after the fact | Files on SD | Hash chain, signature, export verification |

The one that teams forget: **the offensive apps themselves are the most dangerous code on the device**, because they are the ones that touch raw frames and write captures. They deserve the strictest review, not the loosest.

---

## 7.4 What changes in the spec

1. Section 4.2's "authorized lab testing" needs the PMF reality written into it: deauth does not work against WPA3, and the UI must say so before transmitting.
2. Section 5 (defensive centre) needs the detect/report split from 7.2, with the exact confidence labels.
3. Section 6 (offensive environment) needs the explicit exclusions: no jamming, no credential capture, no relay, no beacon flooding outside a lab gate.
4. Section 11 needs the platform threat model from 7.3, since permissions only make sense against named attackers.
