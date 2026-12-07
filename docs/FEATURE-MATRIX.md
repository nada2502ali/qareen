# Feature matrix across the four reference firmwares

Read from their own source trees on 2026-12-07, not from their READMEs. Coverage
and confidence are stated per column, because a matrix that looks complete but
was built from one directory listing is worse than an honest partial one.

| Column | What was actually read | Confidence |
| --- | --- | --- |
| Bruce | src/core/menu_items listing: BleMenu, ClockMenu, ConfigMenu, ConnectMenu, EthernetMenu, FMMenu, FileMenu, GpsMenu, IRMenu, LoRaMenu, OthersMenu, RFIDMenu, RFMenu, ScriptsMenu, WifiMenu, WireToolsMenu | Menu-level, complete for top-level capability |
| Marauder | esp32_marauder file listing (BeaconFrame, EvilPortal, CsiMotionMonitor, FoxHuntTarget, GpsTracker, IPv4Range, CommandLine, Display) plus CommandLine.cpp | File-level, command surface only partly read |
| Ghost ESP | main/managers/ (ap, ble, dial, display, gps, joystick, rgb, sd_card, settings, wifi) and main/core/ (commandline, dns_server, serial_manager, system_manager, callbacks, utils) | Manager level, complete for capability families |
| Flipper | applications/main listing: archive, bad_usb, gpio, ibutton, infrared, lfrfid, nfc, onewire, subghz, u2f | App-level, complete for shipped apps |

Verdicts: build (as-is), build-changed (same capability, different design),
defer (needs hardware or a later phase), refuse (not built, with reason).

| Capability | Bruce | Marauder | Ghost (now read) | Flipper | Verdict |
| --- | --- | --- | --- | --- | --- |
| Passive Wi-Fi scan, AP list, RSSI | WifiMenu | yes | wifi_manager.c | no | build |
| Wi-Fi packet monitor, receive only | no | yes | no sniffer source found | no | build |
| Wi-Fi deauth / disassoc | yes | yes | not in the manager list | no | refuse (file 11) |
| Evil portal / captive portal | no | EvilPortal.cpp | dns_server.c + ap_manager.c | no | refuse (file 11: credential capture and fake site) |
| Beacon spam | no | BeaconFrame.cpp | not in the manager list | no | refuse (no defensive value, disruption only) |
| BLE scan and device list | BleMenu | yes | ble_manager.c | no | build |
| BLE spam / device popups | yes | yes | not in the manager list | no | refuse for v1 (impersonates vendor devices, nuisance only) |
| Sub-GHz receive and capture | RFMenu | partial | not in manager list | subghz | build |
| Sub-GHz replay | RFMenu | no | not in manager list | subghz | build-changed: test captures only, recorded authorisation |
| NFC read (UID, type) | RFIDMenu | no | not in manager list | nfc | build |
| NFC emulate / write | partial | no | not in manager list | nfc | defer (write paths need the hardened loader first) |
| 125 kHz RFID (lfrfid) | RFIDMenu | no | not in manager list | lfrfid | defer (needs the coil hardware) |
| IR receive and replay | IRMenu | no | not in manager list | infrared | build |
| iButton / 1-Wire | no | no | not in manager list | ibutton, onewire | defer (hardware add-on) |
| GPIO tools | WireToolsMenu | no | not in manager list | gpio | build |
| Bad USB (HID) | no | no | not in manager list | bad_usb | defer: possible on S3 native USB, own phase |
| U2F token | no | no | not in manager list | u2f | defer |
| GPS tracking / wardriving | GpsMenu | GpsTracker | gps_manager.c | no | build on boards with GPS |
| LoRa | LoRaMenu | no | not in manager list | no | build on T-Deck (SX1262) |
| Ethernet (W5500) | EthernetMenu | no | not in manager list | no | defer (hardware) |
| CSI motion detection | no | CsiMotionMonitor | not in manager list | no | build (defensive, receive only) |
| Fox hunt / RSSI direction | no | FoxHuntTarget | not in manager list | no | build (receive only) |
| File manager over SD | FileMenu | no | sd_card_manager.c | archive | build (exists) |
| Scripting (JS) | ScriptsMenu | no | not in manager list | no | defer: a script runtime is a permission bypass unless isolated (D38) |
| Clock / RTC display | ClockMenu | no | not in manager list | no | build (exists as settings) |
| Settings and config | ConfigMenu | yes | settings_manager.c | yes | build (exists) |
| Credential-capturing portal | no | yes | ap_manager.c + dns_server.c | no | refuse (file 11) |
| Phishing templates | no | no | not in manager list | no | refuse (file 11) |
| Impersonating a real named person | no | no | not in manager list | no | refuse (file 11) |
| SMS / email pretexts | no | no | not in manager list | no | refuse (file 11) |
| Hardware implant as a feature | no | no | not in manager list | no | refuse (file 11) |
| Masquerade to obtain something from a person | no | no | not in manager list | no | refuse (file 11) |

## Where the union does not fit on one device

- Wi-Fi injection and true monitor mode are not available on ESP32-S3. Anything
  in Marauder that depends on injecting raw 802.11 frames cannot be built on this
  part at all, refused features aside. That is a hardware limit, not a policy.
- Flipper-only capabilities (iButton, 1-Wire, U2F, RFID coil) need hardware this
  board does not have. Deferred, not promised.
- The full union would need more flash than a 6 MB app slot holds once the UI,
  crypto, two radio stacks and a script runtime are in.
- Ghost ESP is now read at manager level: Wi-Fi, AP, BLE, GPS, SD, display, RGB,
  joystick, dial, settings, plus a DNS server and a command line. Its captive
  portal and AP stack are exactly the refused combination, and the default
  credentials failure from file 15 came from its FAQ.
