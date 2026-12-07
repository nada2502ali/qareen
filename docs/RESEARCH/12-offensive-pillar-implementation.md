# 12 - The offensive pillar at the level the hardware actually permits

Every capability in this file ends in one of two things: an exact behaviour with the exact string the screen may show, or a refusal with its reason. Anything that cannot be stated that way does not belong in the product.

**Platform.** Raspberry Pi 5 as the host, ESP32-S3 as the radio co-processor, CC1101 for sub-GHz, nRF24L01+ for 2.4 GHz proprietary, an external PN532-class NFC module, infrared, and USB. ESP-IDF v5.5.6 on the S3 (file 10).

**Method.** Silicon limits come from the vendor documentation at the pinned version: the ESP-IDF Wi-Fi and coexistence pages, the CC1101 datasheet, the Bluetooth stack docs. Protocol limits come from standards and papers. Where a limit is my inference from the two, it says `[inferred]`. Where the honest answer is "nobody documented this, measure it", it says `[verify]` with the test.

---

## 12.1 What the radio and the silicon permit

Five facts set the ceiling for everything below.

**One 2.4 GHz radio, shared.** The ESP32-S3 has a single 2.4 GHz RF module shared by Wi-Fi and Bluetooth through a coexistence module that allocates the radio by priority in time slices ([RF Coexistence, IDF v5.5.6](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/coexist.html)). Wi-Fi monitoring and BLE observation at the same time is time-sharing, not simultaneity. Any screen that implies both are covered continuously is false.

**Raw transmit is a narrow API.** `esp_wifi_80211_tx` sends a raw 802.11 buffer of 24 to 1500 bytes, and the v5.5.6 reference states: "Currently only support for sending beacon/probe request/probe response/action and non-QoS data frame" ([Wi-Fi API, IDF v5.5.6](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/network/esp_wifi.html)). Deauthentication and disassociation are not in that list. That matters more than any other line in this file, and 12.3 explains what it means for the feature everyone assumes exists.

**Receive is promiscuous with filters.** `esp_wifi_set_promiscuous` plus a packet-type filter and a control-subtype filter give management, control and data frames to a callback. There is no documented promise about frames lost while the callback is busy, so the callback has to be a bounded queue writer, not a parser.

**There is no NFC on the S3.** NFC and RFID come from an external reader module. The spec is explicit that a PN532 or WS1850S must not be presented as having the capabilities of a Proxmark (spec 4.5), and that distinction is load bearing for the claim strings.

**Sub-GHz is a modem, not a decoder.** The CC1101 covers 300-348, 387-464 and 779-928 MHz, with OOK, ASK, 2-FSK, 4-FSK, GFSK and MSK, and data rates from 0.6 to 500 kBaud ([CC1101 datasheet, TI](https://www.ti.com/lit/ds/symlink/cc1101.pdf)). It moves bits. Every protocol interpretation above the bit level is our software, which means every protocol claim is ours to defend.

---

## 12.2 Capability table

| # | Capability | Silicon permits | Protocol permits | Defender sees | Evidence we leave | Scope and authorisation | On-screen claim |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | Passive Wi-Fi observation (management frames, metadata) | Yes, promiscuous RX on one channel at a time | Management frames are in the clear unless PMF protects them | Nothing, we only listen | Local capture with channel and RSSI | None beyond being where the user may lawfully be | "Observed 34 BSSIDs on channels 1, 6 and 11. Frame contents were not captured. Channels 2 to 5 and 7 to 10 were not monitored." |
| 2 | Beacon or probe-response injection (broadcast a test SSID) | Yes, explicitly supported frame types | Beacon frames are unauthenticated by design | A new BSSID in any scanner or WIDS | Beacon frames carrying our MAC | Recorded authorisation naming the SSID and channel | "Broadcasting test SSID 'HB-TEST-01' on channel 6. No traffic is forwarded and no client data is collected." |
| 3 | Probe request capture (client device inventory) | Yes, promiscuous RX | Probe requests are broadcast in the clear, though modern devices randomise addresses | Nothing | Capture of client addresses and IEs | Passive, but privacy-sensitive: see 12.3 | "Captured 112 probe requests. Addresses may be randomised and cannot be used to identify a person." |
| 4 | Deauthentication or disassociation injection | Not in the documented API surface | Works only where PMF is absent | A burst of management frames, obvious to any WIDS | Frames with our radio's timing signature | Not offered as a feature (12.5) | Refused. See 12.5 |
| 5 | Action-frame injection (for example BSS transition requests) | Yes, action frames are in the supported list | Action frames are unprotected on non-PMF networks | An unusual action frame | Frames carrying our MAC | Only inside a recorded authorisation | "Sent 1 BSS transition management frame to one client in the lab network. Effect not verified." |
| 6 | WPA/WPA2 handshake capture (EAPOL) | Yes, data frame headers are visible | Requires a client to connect during our capture window | Nothing unusual; a client connecting is normal | EAPOL frames with addresses | Authorisation naming the network, and the capture is treated as sensitive | "Captured an EAPOL 4-way handshake for BSSID ... at 12:04. This does not reveal the passphrase by itself." |
| 7 | PMKID capture (clientless) | Yes, if the AP sends it in the first EAPOL message | Depends on AP behaviour, not on a client | A single association attempt | EAPOL message 1 with RSN IE | Same as row 6 | "Captured a PMKID from BSSID .... Offline recovery depends on passphrase strength and is not guaranteed." |
| 8 | BLE advertisement observation | Yes, observer role on the three advertising channels | Advertising is public by design | Nothing | Advertisements with addresses and payloads | Passive | "Observed 41 BLE advertisers. Addresses may be randomised by the sending device." |
| 9 | BLE advertisement injection (impersonate a device name) | Yes, the controller can advertise arbitrary payloads | Any observer believes the payload | A new advertiser | Our advertisements | Only in a recorded authorisation, and never with a real person's or product's identity | "Advertising as 'HB-TEST' for 30 seconds. Any device nearby may show this name." |
| 10 | Sub-GHz receive and decode (fixed code) | Yes, CC1101 RX | Fixed-code remotes send the same bits every time | Nothing | Captured waveform | Passive | "Captured 1 frame at 433.92 MHz. Decoding depends on the protocol; unrecognised frames are stored raw." |
| 11 | Sub-GHz replay of a captured frame | Yes, CC1101 TX | Works only if the receiver accepts a repeated frame, which is true of fixed-code devices and false of rolling-code devices | A second identical transmission | Our transmission | Authorisation covering the frequency and the target device | "Replayed the captured frame once at 433.92 MHz. This only works if the receiver uses a fixed code." |
| 12 | NFC read (UID, pages, sectors with keys) | Yes, through the external module | UID is not an authentication result; sector access needs keys | A reader field and a read | The read data | Owner of the card or authorisation | "Read UID 04:A2:... A UID is an identifier, not proof of authenticity." |
| 13 | NFC card emulation | Yes, with fidelity limits of the module | Some readers reject slow or imperfect emulation | A card that behaves oddly | Reader-side logs | Test cards only | "Emulating a MIFARE Classic 1K image. Some readers reject emulation because of timing." |
| 14 | Infrared capture and replay | Yes, IR receiver and transmitter | Fixed codes only; no authentication | An IR burst | The burst | Owner of the device | "Replayed 1 IR frame. Devices with rolling codes will ignore it." |
| 15 | USB HID output ("Bad USB" style) | Yes, the S3 and the Pi both enumerate as a HID keyboard | The host cannot distinguish our keystrokes from a keyboard's | A new HID device in the host log, then whatever we typed | The host's own event logs, and our audit record | Only on systems the user owns or is authorised to test (spec 4.7) | "Typed 42 characters into the focused window on the connected host. The host cannot tell this from a keyboard." |
| 16 | USB descriptor inspection | Yes, USB host mode | Nothing to defeat; this is inventory | Nothing | Descriptors | None | "Device reports vendor 0x1234, product 'X', 2 interfaces, HID keyboard and mass storage." |

---

> **What this file publishes, and what it does not.** The analysis is here in full:
> what the silicon and the radio permit, what each capability can and cannot
> conclude, which ones are refused and why, and which published failures apply.
> The operational mechanics are not: no frame construction, no step-by-step for a
> rogue access point, a deauthentication burst or a credential-capturing surface.
> Those are held in the internal register outside this repository. A refusal that
> also withholds the recipe is a stronger position than one that publishes it.

> **What this file publishes, and what it does not.** The analysis is here in full:
> what the silicon and the radio permit, what each capability can and cannot
> conclude, which ones are refused and why, and which published failures apply.
> The operational mechanics are not: no frame construction, no step-by-step for a
> rogue access point, a deauthentication burst or a credential-capturing surface.
> Those are held in the internal register outside this repository. A refusal that
> also withholds the recipe is a stronger position than one that publishes it.

## 12.3 The ones people get wrong

### Passive Wi-Fi observation

What it can conclude: which BSSIDs were on the air, with which SSID, security configuration, channel, signal strength and timing, on the channels we visited, during the window we visited them.

What it cannot conclude: anything about content, anything about intent, and anything about a person. Vanhoef and colleagues showed that even with MAC address randomisation, information elements in probe requests and other standard features allow tracking of unassociated devices ([Why MAC Address Randomization is not Enough](https://papers.mathyvanhoef.com/asiaccs2016.pdf), AsiaCCS 2016). That cuts both ways for us: it is why "we only see addresses" is not a privacy guarantee, and it is why we must not build a tracking feature on top of it. A device inventory is a fact. "This is the same person as yesterday" is an inference we do not make.

### Deauthentication exists only where PMF is absent

The frame is a management frame, unauthenticated before 802.11w, which is why anyone can forge one. On a network with protected management frames in use, the attack mostly stops working, and on a WPA3 network PMF is required (file 08 covers this with the standards citations). Two consequences for the pillar: the capability is conditional on the target network's configuration, and on the networks where it would work it is also the capability that turns a passive assessment into an active disruption.

There is a third consequence that almost nobody states. At IDF v5.5.6 the documented raw-transmit surface does not include deauthentication frames (12.1). Projects in this space do send them through the same call, which means either the driver accepts more than the documentation lists, or those projects patch the stack. `[verify]` Bench test: the procedure is deliberately not written here. It is a frame-construction recipe for a capability we refuse to ship, so it lives in the internal register outside this repository. What can be said in public is the shape of the answer: a return code from the driver plus an independent observation on a second radio. Until that test has run, no document here claims the capability exists on our stack. This is a good example of a claim that is true of the ecosystem and unproven for us.

### Sub-GHz replay depends entirely on the receiver's code scheme

Fixed-code remotes send the same bits every time. Replay works, and there is nothing cryptographic to break.

Rolling-code remotes (KeeLoq and its relatives) send a counter-derived code and the receiver rejects a repeat. Replay fails. The published breaks are real but they are not replay: Eisenbarth and colleagues recovered the manufacturer key and then a transmitter's key using differential power analysis on the transmitter, and with the manufacturer key they could clone a remote from at most two eavesdropped messages ([On the Power of Power Analysis in the Real World](https://iacr.org/archive/crypto2008/51570204/51570204.pdf), CRYPTO 2008). That is a laboratory attack requiring physical access to a transmitter for the power traces. A handheld radio with a CC1101 cannot do it.

So the honest product line is: replay works on fixed-code devices, which is a large share of cheap remotes and gate motors; rolling-code devices require a side-channel attack we do not implement, and any product that claims otherwise is either lying or shipping something that does not work. Bruce's own tracker shows the adjacent failure: a receive buffer of 64 symbols truncated KeeLoq-length frames and the decoder silently dropped them ([#3157](https://github.com/BruceDevices/firmware/issues/3157)). Capture completeness is a real bug class, not a hypothetical.

### What an NFC reader can and cannot do

A PN532-class reader reads a UID, which is not authentication, and reads and writes memory sectors if it has the keys. MIFARE Classic's Crypto1 cipher was reverse engineered and broken in 2008, and cloning cards was demonstrated ([Dismantling MIFARE Classic](https://www.cs.ru.nl/~rverdult/Dismantling_MIFARE_Classic-ESORICS_2008.pdf), ESORICS 2008, LNCS 5283). So for Classic, a reader module plus keys is a cloning tool, and that is a fact about the card, not about our hardware.

What it cannot do: emulate with the timing fidelity of a real card (Unleashed reports 1.5 to 5 times slower replies, which is why some readers reject emulation, [#1252](https://github.com/DarkFlippers/unleashed-firmware/issues/1252)), perform full Proxmark-class research on higher-layer protocols, or attack DESFire with anything like the same ease. The spec's instruction to keep the distinction visible is correct and should be enforced in the UI, not just the docs.

### What a HID payload actually is

A USB HID device is a keyboard. The host has no protocol-level way to know whether a human or a microcontroller is typing. BadUSB's contribution was showing that device firmware itself can be reprogrammed to change a device's class after enumeration, hidden from the user ([BadUSB, Nohl and Lell, Black Hat 2014](https://srlabs.de/_app/immutable/assets/SRLabs-BadUSB-BlackHat-v1.rrIaiEqs.pdf)), and later work demonstrates malicious HID bypassing operating-system controls, group policy and antivirus in a test lab ([Bypassing Multiple Security Layers Using Malicious USB Human Interface Device](https://www.scitepress.org/Papers/2023/116771/116771.pdf), 2023).

What the payload can do is bounded by the session it types into: it runs with the privileges of the logged-in user, it cannot click through a UAC or authorisation prompt it cannot see, and it is limited by how fast a keyboard can type and how long the target takes to respond. What it cannot do is anything the user could not do at that keyboard. The detection story is real and does not depend on the payload: a new HID device appearing in the host's device log, USB port control policy, and behavioural rules on rapid scripted input.

For us this is the capability with the highest ratio of harm to value, and the spec already restricts it to systems the user owns or is authorised to test. 12.5 makes that concrete.

### BLE

Advertising is public. Anyone can send an advertisement claiming any name, and modern phones randomise their addresses, so an address is not an identity. What we can honestly say is "an advertiser claiming the name X was observed", never "device X is present". Connecting to a peripheral is a different act with its own authorisation question, and GATT enumeration of a device the user does not own is out of scope.

---

## 12.4 The claim strings, as a set

These are the sentences the UI is allowed to print for the capabilities we build. They are written to be true even when the finding is wrong, which is the test.

| Situation | Allowed | Forbidden |
| --- | --- | --- |
| Passive observation summary | "Observed N BSSIDs on channels A, B, C between T1 and T2. Channels D to E were not monitored." | "Scanned the area for networks" |
| Test SSID broadcast | "Broadcasting test SSID 'HB-TEST-01' on channel 6. No traffic is forwarded." | "Created a rogue access point" |
| Handshake capture | "Captured an EAPOL handshake for BSSID .... This does not by itself reveal the passphrase." | "Cracked the network" |
| Sub-GHz replay | "Replayed 1 frame at 433.92 MHz. Works only against fixed-code receivers." | "Cloned the remote" |
| NFC read | "Read UID 04:A2:... A UID is an identifier, not proof of authenticity." | "Authenticated card" |
| HID output | "Typed 42 characters into the focused window on the connected host." | "Executed payload" |
| BLE observation | "An advertiser claiming the name 'X' was observed at RSSI -71." | "Device X is nearby" |
| Any transmit | "Transmitted N frames on channel C at time T. Effect on the target was not verified." | "Attack successful" |

The last row is the discipline Marauder lacks: a beacon spam that put frames on the air with empty SSIDs and a deauth against a 5 GHz AP that did nothing were both reported as working features ([#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694)). A call returning success is not an effect.

---

## 12.5 Refusals, with reasons

| Refused | Reason |
| --- | --- |
| Deauthentication or disassociation as a shipping feature | Its only purpose is to disrupt someone's connection. In Egypt, Law 175/2018 art. 21 covers disrupting or obstructing a network (file 11). The spec already excludes jamming and interference; deauth belongs in the same category, and the documented API does not support it anyway (12.1). |
| Any credential-capturing surface, including a captive portal in lab mode | The feature exists to collect secrets from people who did not consent (file 11, art. 24 in Egypt criminalises the fake site itself). No version ships. |
| Rolling-code bypass claims | We cannot do it with this hardware (12.3). A claim we cannot meet is worse than a missing feature. |
| "Proxmark equivalent" or "full NFC research" wording for a PN532-class module | The module cannot do it, and the spec already forbids the claim (spec 4.5). |
| BLE spam (advertisement floods aimed at phones) | It is a nuisance attack on bystanders, it has caused real-world disruption in the Flipper ecosystem, and it crashed the Marauder implementation outright ([#1688](https://github.com/justcallmekoko/ESP32Marauder/issues/1688)). |
| Transmit outside the ISM bands the module is certified for, or above the duty cycle the jurisdiction allows | Certification and law, not preference. The CC1101's bands are the hardware limit; the duty cycle is the regulator's. |
| HID payloads against systems the user does not own | Spec 4.7, and file 11's line on third parties. |

---

## 12.6 Bench tests that must pass before any of this ships

1. **Raw transmit surface.** Withheld from this repository on purpose: the procedure is a frame-construction recipe for a capability we refuse to ship, and publishing it would hand over the thing the refusal is about. The test is recorded in the internal register. Its pass condition is a return code and an independent observation on a second radio, and its result decides whether any document may mention the capability.
2. **Supported-frame behaviour.** Send a beacon and a probe response, confirm with a second device that the SSID and security fields are as intended, and confirm the sequence number behaviour with `en_sys_seq` both ways.
3. **Promiscuous throughput.** At a busy site, count frames delivered versus frames the second radio captured. This gives the loss rate that every coverage claim depends on.
4. **Coexistence cost.** Measure Wi-Fi frames per second with BLE scanning off and on. The difference is the honest cost of "both at once".
5. **Sub-GHz capture completeness.** Capture a known KeeLoq-length frame and confirm the buffer holds the whole thing (Bruce's failure, [#3157](https://github.com/BruceDevices/firmware/issues/3157)).
6. **Replay fidelity.** Replay a fixed-code frame into a receiver and confirm it actuates. Then confirm a rolling-code receiver ignores it, so the claim string is tested, not assumed.
7. **HID enumeration and typing.** On each host OS we support, confirm the device enumerates as a keyboard, type a known string, and record what the host logs.
