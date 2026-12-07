# Source ledger

Every source used in this dossier, with its URL, type, date where visible, what it supports, and confidence. Link check run 2026-12-07: 124 unique URLs, 119 returned 200 or a redirect. The five exceptions are listed at the bottom with the reason.

Confidence scale: **high** = primary source, read in full; **medium** = primary source read in part, or a secondary source making a factual claim; **low** = used only as context, no claim rests on it.

## Standards, frameworks, official documentation

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| NIST SP 800-193, Platform Firmware Resiliency | https://csrc.nist.gov/pubs/sp/800/193/final | Standard | 2018 | Protect/detect/recover triad, recovery design | high |
| NIST SP 800-154 (IPD), Data-Centric Threat Modeling | https://csrc.nist.gov/pubs/sp/800/154/ipd | Draft standard | draft | Threat modelling method | medium |
| NIST SP 800-86, Integrating Forensic Techniques | https://csrc.nist.gov/pubs/sp/800/86/final | Standard | 2006 | Evidence acquisition and handling | high |
| RFC 3227, Guidelines for Evidence Collection | https://www.rfc-editor.org/rfc/rfc3227 | Standard | 2002 | Record times, avoid altering originals | high |
| ISO/IEC 27037:2012 | https://www.iso.org/standard/44381.html | Standard | 2012 | Chain of custody, evidence handling | medium |
| RFC 6962, Certificate Transparency | https://www.rfc-editor.org/rfc/rfc6962 | Standard | 2013 | Append-only Merkle log pattern | high |
| TUF specification | https://theupdateframework.github.io/specification/latest/ | Spec | 2026 (v1.0.37) | Rollback, freeze, key-compromise defences | high |
| Uptane | https://uptane.org/ | Framework | current | Director/image split, compromise resilience | medium |
| RFC 9019, IoT firmware update architecture | https://www.rfc-editor.org/info/rfc9019/ | Standard | 2021 | Update architecture for constrained devices | medium |
| RFC 9124, SUIT manifest information model | https://www.rfc-editor.org/rfc/rfc9124.html | Standard | 2021 | Manifest field checklist | medium |
| Android Verified Boot | https://source.android.com/docs/security/features/verifiedboot/avb | Vendor doc | current | Rollback index outside the image | high |
| Android permissions overview | https://developer.android.com/guide/topics/permissions/overview | Vendor doc | current | Permission model lessons | high |
| AOSP app security | https://source.android.com/docs/security/overview/app-security | Vendor doc | current | Kernel-enforced isolation | high |
| Landlock (kernel docs) | https://docs.kernel.org/userspace-api/landlock.html | Kernel doc | current | Unprivileged sandboxing for plugins | high |
| capabilities(7) | https://man7.org/linux/man-pages/man7/capabilities.7.html | Man page | current | Least privilege without root | high |
| Saltzer and Schroeder, Protection of Information | https://web.mit.edu/Saltzer/www/publications/protection/ | Paper (classic) | 1975 | Eight design principles | high |
| Anderson, Security Engineering (3rd ed) | https://www.cl.cam.ac.uk/~rja14/book.html | Book | 2020 | Systems view, case studies | medium |
| PSA Certified Level 3 | https://www.psacertified.org/get-certified/silicon-vendor/overview/level-3/ | Framework | current | Silicon assurance vocabulary | low |
| ESP32-S3 security overview | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/security.html | Vendor doc | current | Secure boot, flash encryption, per-device key, JTAG, DS | high |
| ESP-IDF secure boot v2 | https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/secure-boot-v2.html | Vendor doc | current | Secure boot mechanics | medium |
| ESP-IDF security enablement workflows | https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/security-features-enablement-workflows.html | Vendor doc | current | Required order of flash encryption and secure boot | high |
| esp-idf issue 16084 | https://github.com/espressif/esp-idf/issues/16084 | Issue | current | Flash encryption cannot be enabled after secure boot v2 | high |
| ESP32-S3 DS peripheral | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/ds.html | Vendor doc | current | Non-readable private key for signing | high |
| ESP32-S3 HMAC peripheral | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/hmac.html | Vendor doc | current | Key derivation without exposing the secret | medium |
| ESP32-S3 OTA | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html | Vendor doc | current | OTA and rollback mechanics | medium |
| ESP-IDF flash encryption | https://github.com/espressif/esp-idf/blob/master/docs/en/security/flash-encryption.rst | Vendor doc | current | Flash encryption behaviour | medium |
| Flipper OTA process | https://developer.flipper.net/flipperzero/doxygen/ota_updates.html | Vendor doc | current | Updater stages; CRC32 integrity check | high |
| Flipper firmware recovery | https://docs.flipper.net/zero/basics/firmware-update/firmware-recovery | Vendor doc | current | DFU recovery path | high |
| Unleashed recovery | https://wiki.unleashedflip.com/start/recovery | Project doc | current | Stepped recovery for a dead device | high |
| GhostESP FAQ | https://docs.ghostesp.net/latest/getting-started/faq/ | Project doc | current | Default AP creds, web auth off by default | high |

## Advisories and CVEs

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| AR2023-005 EMFI bypass (CVE-2023-35818) | https://documentation.espressif.com/AR2023-005%20Security%20Advisory%20Concerning%20Bypassing%20Secure%20Boot%20and%20Flash%20Encryption%20Using%20EMFI%20EN.html | Vendor advisory | 2023-07-11 | Secure boot v2 + flash encryption bypass on ESP32 v3.0 | high |
| CVE-2019-17391 fault injection and eFuse | https://www.espressif.com/en/news/Security_Advisory_Concerning_Fault_Injection_and_eFuse_Protections | Vendor advisory | 2019 | eFuse protections defeated by FI | high |
| AR2023-007 CPA + FI on C3/C6 (Chinese) | https://documentation.espressif.com/AR2023-007%20%E5%85%B3%E4%BA%8E%E4%BD%BF%E7%94%A8%20CPA%20%E5%92%8C%20FI%20%E6%94%BB%E5%87%BB%E7%BB%95%E8%BF%87%20ESP32-C3%20%E5%92%8C%20ESP32-C6%20%E5%AE%89%E5%85%A8%E5%90%AF%E5%8A%A8%E5%8F%8A%20flash%20%E5%8A%A0%E5%AF%86%E7%9A%84%E5%AE%89%E5%85%A8%E5%85%AC%E5%91%8A%20CN.html | Vendor advisory | 2023 | CPA and FI bypass on C3/C6 | high |
| AR2021-004 Bluetooth advisory | https://documentation.espressif.com/AR2021-004%20Bluetooth%20Security%20Advisory-EN.html | Vendor advisory | 2021 | BrakTooth and BIAS CVE list affecting ESP32 | high |
| Tarlogic, ESP32 hidden HCI vendor commands | https://www.tarlogic.com/blog/esp32-hidden-hci-vendor-commands/ | Research | 2025-03-20 | 29 undocumented commands, CVE-2025-27840 | high |
| Espressif response on ESP32 Bluetooth | https://www.espressif.com/en/news/response_esp32_bluetooth | Vendor statement | 2025-03-10 | "Backdoor" framing corrected; debug commands | high |
| Courk, breaking flash encryption | https://courk.cc/breaking-flash-encryption-of-espressif-parts | Research | 2024-01-08 | Power side-channel key recovery | high |
| Unlimited Results, ESP32 v3 firmware encryption | https://eprint.iacr.org/2023/090.pdf | Paper | 2023 | FI-based firmware decryption | medium |
| BrakTooth paper | https://www.usenix.org/system/files/usenixsecurity22-garbelini.pdf | Paper | 2022 | Bluetooth link manager fuzzing | medium |
| BrakTooth disclosure | https://asset-group.github.io/disclosures/braktooth/disclosure.html | Research | 2021 | Affected vendors and CVE list | medium |
| KNOB attack | https://knobattack.com/ | Research | 2019 | Entropy downgrade in key negotiation | high |
| KNOB paper (CVE-2019-9506) | https://www.usenix.org/sites/default/files/cdn/sec19-antonioli.pdf | Paper | 2019 | Attack mechanics | medium |
| KRACK | https://www.krackattacks.com/ | Research | 2017 | Nonce reuse from key reinstallation | high |
| KRACK paper | https://papers.mathyvanhoef.com/ccs2017.pdf | Paper | 2017 | Technical detail | medium |
| FragAttacks | https://www.fragattacks.com/ | Research | 2021 | Frame aggregation and fragmentation flaws | high |
| FragAttacks paper | https://www.usenix.org/system/files/sec21-vanhoef.pdf | Paper | 2021 | Technical detail | medium |
| Nohl and Plötz, reverse-engineering a cryptographic RFID tag | https://static.usenix.org/events/sec08/tech/full_papers/nohl/nohl_html/ | Paper | 2008 | MIFARE Classic break | high |
| Garcia et al., Dismantling MIFARE Classic | https://www.cs.ru.nl/~rverdult/Dismantling_MIFARE_Classic-ESORICS_2008.pdf | Paper | 2008 | Crypto-1 weaknesses | medium |
| Nonce-Disrespecting Adversaries (GCM) | https://files.usenix.org/s3fs-public/cdn/woot16-paper-bock.pdf | Paper | 2016 | Practical forgery on GCM nonce reuse | high |
| AES-GCM nonce reuse walkthrough | https://frereit.de/aes_gcm/ | Blog (technical) | current | Failure mode explained | medium |
| Wikipedia: Flipper Zero | https://en.wikipedia.org/wiki/Flipper_Zero | Encyclopedia | current | Background only | low |
| Wikipedia: MIFARE | https://en.wikipedia.org/wiki/MIFARE | Encyclopedia | current | Background, Crypto-1 context | low |
| Wikipedia: ESP32 | https://en.wikipedia.org/wiki/ESP32 | Encyclopedia | current | Background only | low |

## Project trackers (primary evidence for section 2)

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| Bruce, T-Display-S3 Touch bootloop | https://github.com/BruceDevices/firmware/issues/3099 | Issue | 2025-11-15 | Stack canary in InputHandler, 4096-byte stack | high |
| Bruce, stack size fix PR | https://github.com/BruceDevices/firmware/pull/3185 | PR | 2026 | Fix for the bootloop, closed-as-stale history | high |
| Bruce, ESP32-C5 PSRAM boot loop | https://github.com/BruceDevices/firmware/issues/3144 | Issue | 2026-11-25 | Boot loop matching AR2026-002 | high |
| Bruce, nRF24 not found on shared SPI | https://github.com/BruceDevices/firmware/issues/3148 | Issue | 2026-11-27 | Radio absent across three releases | high |
| Bruce, RMT RX truncation | https://github.com/BruceDevices/firmware/issues/3157 | Issue | 2026-11-28 | Silent frame truncation | high |
| Bruce, config wiped after NTP | https://github.com/BruceDevices/firmware/issues/3103 | Issue | 2026-11-16 | Non-atomic config write | high |
| Bruce, heap/OOM fix PR | https://github.com/BruceDevices/firmware/pull/3139 | PR | 2026-11-24 | OOM on boards without PSRAM | high |
| Bruce, web UI hardening PR | https://github.com/BruceDevices/firmware/pull/3165 | PR | 2026 | Buffer over-read, state reset, weak token | high |
| Bruce, bricked M5StickC | https://github.com/BruceDevices/firmware/issues/1115 | Issue | 2025-04-22 | Bricking and hardware recovery | high |
| Bruce, CYD dead after flash | https://github.com/BruceDevices/firmware/issues/506 | Issue | 2024-12-01 | Flasher stall, recovery, maintainer reply | high |
| Marauder, firmware validation header | https://github.com/justcallmekoko/ESP32Marauder/issues/1294 | Issue (open) | 2026-06-06 | No hardware binding in SD update | high |
| Marauder, bricked after SD update | https://github.com/justcallmekoko/ESP32Marauder/issues/595 | Issue | 2024-10-28 | Real brick from update path | high |
| Marauder, Flipper devboard boot loop | https://github.com/justcallmekoko/ESP32Marauder/issues/1713 | Issue (open) | 2026-11-28 | Shipped target crashes at boot | high |
| Marauder, Cardputer no boot | https://github.com/justcallmekoko/ESP32Marauder/issues/1655 | Issue (open) | 2026-10-23 | StoreProhibited, black screen | high |
| Marauder, BLE Spam crash | https://github.com/justcallmekoko/ESP32Marauder/issues/1688 | Issue (open) | 2026-11-04 | InstrFetchProhibited at PC 0 | high |
| Marauder, C5 beacon/deauth ineffective | https://github.com/justcallmekoko/ESP32Marauder/issues/1694 | Issue | 2026-11-15 | Silent feature failure | high |
| Marauder, CSI join failure | https://github.com/justcallmekoko/ESP32Marauder/issues/1690 | Issue | 2026-11-08 | Feature never receives data | high |
| Marauder, memory roadmap | https://github.com/justcallmekoko/ESP32Marauder/issues/1621 | Issue (open) | 2026 | Heap churn programme | high |
| Marauder, capture buffer ownership | https://github.com/justcallmekoko/ESP32Marauder/issues/1624 | Issue (open) | 2026 | Ownership-swapped buffers | high |
| Marauder, bounded event ring | https://github.com/justcallmekoko/ESP32Marauder/issues/1622 | Issue (open) | 2026 | Deferred callback design | high |
| Marauder, memory diagnostics | https://github.com/justcallmekoko/ESP32Marauder/issues/1627 | Issue (open) | 2026 | Largest free block tracking | high |
| Marauder, repository and README | https://github.com/justcallmekoko/ESP32Marauder | Repo | 2026-12-07 | Hardware identity, FCC ID note | high |
| Ghost ESP, archived repo | https://github.com/Spooks4576/Ghost_ESP | Repo | 2026-12-07 | Archived, README says dead | high |
| Ghost ESP, BFFB SD not recognised | https://github.com/Spooks4576/Ghost_ESP/issues/117 | Issue | 2024-12-14 | Generic target, missing board support | high |
| Ghost ESP, BLE crash | https://github.com/Spooks4576/Ghost_ESP/issues/111 | Issue | 2024-11-29 | Crash with no detail | medium |
| Ghost ESP, flashing problem | https://github.com/Spooks4576/Ghost_ESP/issues/132 | Issue | 2025-01-07 | Flashing as a support category | high |
| Ghost ESP, CI dependency on R2 | https://github.com/Spooks4576/Ghost_ESP/issues/150 | Issue | 2025 | Build pipeline dependency | high |
| Ghost ESP, support channel | https://github.com/Spooks4576/Ghost_ESP/issues/118 | Issue | 2024 | Discord-only support | high |
| Ghost ESP, troubleshooting wiki | https://github.com/Spooks4576/Ghost_ESP/wiki/Troubleshooting | Wiki | current | Support documentation | high |
| Flipper, Type 4 tag stack overflow | https://github.com/flipperdevices/flipperzero-firmware/issues/4485 | Issue (open) | 2026 | VLA sized by tag length | high |
| Flipper, NFC Type 4 fix | https://github.com/flipperdevices/flipperzero-firmware/issues/4486 | Issue/PR | 2026 | Bound check added | high |
| Flipper, exFAT 0-byte files | https://github.com/flipperdevices/flipperzero-firmware/issues/4464 | Issue | 2026 | Data loss in filesystem | high |
| Flipper, FatFs upstream patches | https://github.com/flipperdevices/flipperzero-firmware/issues/4477 | Issue | 2026 | Fix path | high |
| Flipper, FAT 2-second field | https://github.com/flipperdevices/flipperzero-firmware/issues/4543 | Issue (open) | 2026 | Wrong file times | high |
| Flipper, RTC loses a second per boot | https://github.com/flipperdevices/flipperzero-firmware/issues/4544 | Issue (open) | 2026 | Time base defect | high |
| Flipper, BLE bonding keys not persisted | https://github.com/flipperdevices/flipperzero-firmware/issues/4516 | Issue (open) | 2026 | Key storage lifecycle bug | high |
| Flipper, BLE key storage fix | https://github.com/flipperdevices/flipperzero-firmware/issues/4515 | Issue/PR | 2026 | Callback preserved | high |
| Flipper, expansion service crash | https://github.com/flipperdevices/flipperzero-firmware/issues/4531 | Issue (open) | 2026 | furi_check on a valid contract | high |
| Flipper, USB CLI dead after host session | https://github.com/flipperdevices/flipperzero-firmware/issues/4532 | Issue (open) | 2026 | Transport state breaks input | high |
| Flipper, storage CLI 1 s timeout | https://github.com/flipperdevices/flipperzero-firmware/issues/4526 | Issue (open) | 2026 | Arbitrary timeout | high |
| Flipper, OOM on NFC read | https://github.com/flipperdevices/flipperzero-firmware/issues/4513 | Issue (open) | 2026 | Crash instead of dialog | high |
| Flipper, repo | https://github.com/flipperdevices/flipperzero-firmware | Repo | 2026-12-07 | Language, project identity | high |
| Momentum, PIN lock bypass report | https://github.com/Next-Flip/Momentum-Firmware/issues/599 | Issue (closed) | 2026-11-12 | PIN bypass claim, private disclosure request | medium |
| Momentum, autolock commit | https://github.com/Joni-Lover/Momentum-Firmware/commit/1a9aca2d8c6e1c8625ea5200423844973621a696 | Commit | current | "always autolock if pin set" | medium |
| Momentum, EMV loader heap overflow | https://github.com/Next-Flip/Momentum-Firmware/issues/553 | Issue (open) | 2026-06-04 | File format memory safety | high |
| Momentum, EMV TLV bounds | https://github.com/Next-Flip/Momentum-Firmware/issues/573 | Issue (open) | 2026 | Card-controlled lengths | high |
| Momentum, .sub corruption after transmit | https://github.com/Next-Flip/Momentum-Firmware/issues/564 | Issue (open) | 2026-07-10 | Data loss | high |
| Momentum, OOM in Sub-GHz | https://github.com/Next-Flip/Momentum-Firmware/issues/567 | Issue (open) | 2026-07-11 | OOM on normal flows | high |
| Momentum, OOM (second) | https://github.com/Next-Flip/Momentum-Firmware/issues/555 | Issue (open) | 2026 | Repeated OOM | high |
| Momentum, NFC bus fault | https://github.com/Next-Flip/Momentum-Firmware/issues/598 | Issue (open) | 2026 | Crash on write | high |
| Momentum, replay crash | https://github.com/Next-Flip/Momentum-Firmware/issues/593 | Issue (open) | 2026 | Crash in Sub-GHz | high |
| Momentum, emulate missing file crash | https://github.com/Next-Flip/Momentum-Firmware/issues/592 | Issue (open) | 2026 | Crash on bad input | high |
| Momentum, reboot loop after mntm-009 | https://github.com/Next-Flip/Momentum-Firmware/issues/383 | Issue (closed) | 2025-03-14 | Update failure, SD format fix | high |
| Momentum, repo | https://github.com/Next-Flip/Momentum-Firmware | Repo | 2026-12-07 | Language, project identity | high |
| Unleashed, Furi realloc/calloc | https://github.com/DarkFlippers/unleashed-firmware/issues/1238 | Issue | 2026 | Allocator memory safety | high |
| Unleashed, allocator fix | https://github.com/DarkFlippers/unleashed-firmware/issues/1243 | Issue/PR | 2026 | Fix | high |
| Unleashed, TextInput overflow | https://github.com/DarkFlippers/unleashed-firmware/issues/1234 | Issue | 2026 | GUI stack overflow | high |
| Unleashed, TextInput fix | https://github.com/DarkFlippers/unleashed-firmware/issues/1239 | Issue/PR | 2026 | Fix | high |
| Unleashed, ir universal reboot | https://github.com/DarkFlippers/unleashed-firmware/issues/1201 | Issue | 2026 | NULL deref on release build | high |
| Unleashed, ir universal fix | https://github.com/DarkFlippers/unleashed-firmware/issues/1211 | Issue/PR | 2026 | Fix | high |
| Unleashed, wrong signal transmitted | https://github.com/DarkFlippers/unleashed-firmware/issues/1235 | Issue | 2026 | UI state diverges from transmitted frame | high |
| Unleashed, MIFARE emulation timing | https://github.com/DarkFlippers/unleashed-firmware/issues/1252 | Issue (open) | 2026 | Timing correctness | high |
| Unleashed, unit tests in CI | https://github.com/DarkFlippers/unleashed-firmware/issues/1206 | Issue | 2026 | Test discipline | high |
| Unleashed, subghz test failures | https://github.com/DarkFlippers/unleashed-firmware/issues/1205 | Issue | 2026 | Test coverage gaps | high |
| Unleashed, NFC Magic crash | https://github.com/DarkFlippers/unleashed-firmware/issues/1193 | Issue | 2026 | furi_check on write path | high |
| Unleashed, README (furi core) | https://github.com/DarkFlippers/unleashed-firmware | Repo | 2026-12-07 | Architecture: Furi core | high |
| Bruce, repo | https://github.com/BruceDevices/firmware | Repo | 2026-12-07 | AGPL, language, description | high |
| Bruce, build docs | https://wiki.bruce.computer/development/building-from-source/ | Project doc | current | PlatformIO build | high |

## Non-English sources

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| Habr, pentester two-year field review (RU) | https://habr.com/ru/companies/bastion/articles/820279/ | Article | current | Field reliability, regional limits, fix latency, legal exposure | high |
| Habr, Sub-GHz and external modules (RU) | https://habr.com/ru/articles/795253/ | Article | current | Antenna-limited range, module naming | high |
| Habr, how to find and lose a backdoor in ESP32 (RU) | https://habr.com/ru/companies/bastion/articles/907362/ | Article | 2025-05-15 | CVE-2025-27840 technical detail and timeline | high |
| Habr, undocumented ESP32 Bluetooth commands (RU) | https://habr.com/ru/articles/889248/ | Article | 2025-03-09 | News framing of the same finding | medium |
| Habr, CVE-2020-13629 walkthrough (RU) | https://habr.com/ru/companies/ruvds/articles/522080/ | Article | 2020-10-05 | ROM downloader, warm-reset SRAM, OTP bit | high |
| Xaker, RollJam (RU) | https://xakep.ru/2015/08/07/rolljam/ | Article | 2015-08-07 | Rolling-code capture mechanism | high |
| ohranki.ru, code grabbers and defence (RU) | https://ohranki.ru/index.php?page=articles&part=grabber | Article | unknown | Vocabulary only, search-only | low |
| 计算机学报, embedded firmware security analysis (ZH) | http://cjc.ict.ac.cn/online/onlinepaper/yyc-202159171541.pdf | Journal paper | 2021-05 | Firmware analysis techniques, why x86 methods fail | high |
| 计算机应用, PUF two-factor RKE protocol (ZH) | https://www.joca.cn/CN/10.11772/j.issn.1001-9081.2022111802 | Journal paper | 2023-11 | Anti-cloning design with PUF | high |
| 安全内参, NFC relay MaaS analysis (ZH) | https://www.secrss.com/articles/87289 | Vendor research | 2026-01 | Industrialised NFC relay ecosystem | high |
| FreeBuf, Flipper Zero introduction (ZH) | https://www.freebuf.com/sectool/385317.html | Article | 2023-11-30 | SD card requirement, flashing culture | medium |
| iThome Ironman, Flipper Zero day 8 (ZH-TW) | https://ithelp.ithome.com.tw/articles/10356034 | Article | 2024-09-22 | Buyer experience | low |
| bilibili, firmware choice and unbricking (ZH) | https://www.bilibili.com/video/BV1m6421Z747/ | Video | unknown | Bricking as a mainstream problem | low |
| Espressif AR2023-005 (ZH) | https://documentation.espressif.com/AR2023-005%20%E6%9C%89%E5%85%B3%E5%88%A9%E7%94%A8%20EMFI%20%E7%BB%95%E8%BF%87%E5%AE%89%E5%85%A8%E5%90%AF%E5%8A%A8%E5%92%8C%20flash%20%E5%8A%A0%E5%AF%86%E7%9A%84%E5%AE%89%E5%85%A8%E5%85%AC%E5%91%8A%20CN.html | Vendor advisory | 2023 | Same content, Chinese edition | medium |
| Espressif CVE-2019-17391 (ZH) | https://www.espressif.com/zh-hans/news/Security_Advisory_Concerning_Fault_Injection_and_eFuse_Protections | Vendor advisory | 2019 | Same content, Chinese edition | medium |

## Link-check exceptions (2026-12-07)

| URL | Code | Why it is still in the dossier |
| --- | --- | --- |
| https://eprint.iacr.org/2023/090.pdf | 403 | Bot-blocked for scripted clients. Page was returned to the search engine and is a live IACR eprint. |
| https://www.iso.org/standard/44381.html | 403 | ISO blocks scripted requests. Standard exists and is widely cited; the claim drawn from it is generic. |
| https://www.bilibili.com/video/BV1m6421Z747/ | 412 | Anti-bot challenge. Title and URL came from search results; used only as evidence that unbricking is a common topic, not for a technical claim. |
| https://www.freebuf.com/sectool/385317.html | 405 | Returns 405 to HEAD-style requests; the page content was fetched and read in full earlier in the research. |
| https://github.com/pr3y/Bruce/issues/1115 | 404 | Repository moved to `BruceDevices/firmware`. All links in this dossier use the current path, which returns 200. |

## Phase 2 sources (files 05 to 09)

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| ESP-IDF Secure Boot v2, ESP32-S3 | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html | Vendor doc | current | RSA-PSS parameters, 3 digest slots, revocation, post-enable restrictions | high |
| ESP-IDF flash encryption, ESP32-S3 | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/flash-encryption.html | Vendor doc | current | XTS-AES-128/256 key layout, PSRAM encryption | high |
| ESP-IDF OTA, ESP32-S3 | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html | Vendor doc | current | App rollback states, anti-rollback, 16-bit secure version | high |
| ESP-IDF HMAC peripheral | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/hmac.html | Vendor doc | current | Key purposes 5/6/7, DS and JTAG use | high |
| ESP-IDF DS peripheral | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/ds.html | Vendor doc | current | Non-readable RSA private key | high |
| ESP-IDF fatal errors, ESP32-S3 | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/fatal-errors.html | Vendor doc | current | End-of-stack watchpoint, stack protector options | high |
| Espressif, fuzzing ESP-IDF components | https://developer.espressif.com/blog/2026/01/fuzzing/ | Vendor blog | 2026-01-07 | Host-side fuzzing, AFL++, corpus practice | high |
| libFuzzer documentation | https://llvm.org/docs/LibFuzzer.html | Tool doc | current | Harness contract, sanitizer integration | high |
| ESP32-S3 product page | https://www.espressif.com/en/products/socs/esp32-s3 | Vendor page | current | 2.4 GHz b/g/n, BLE 5 only, no BT Classic | high |
| NIST SP 800-153 | https://csrc.nist.gov/pubs/sp/800/153/final | Standard | 2012 | WLAN security monitoring, rogue AP guidance | high |
| IEEE 802.11w-2009 | https://standards.ieee.org/ieee/1036/3736/ | Standard | 2009 | Protected management frames | medium |
| WPA3 Specification v4.0 | https://www.wi-fi.org/system/files/WPA3%20Specification%20v4.0.pdf | Specification | current | PMF required in WPA3 BSS (MFPC/MFPR) | high |
| Karazin University, deauth attack analysis and detection | https://periodicals.karazin.ua/mia/en/article/download/17803/16352/34959 | Paper | 2021 | Existing detection methods insufficient; rule-based proposal | medium |
| pcapng capture file format (IETF draft) | https://datatracker.ietf.org/doc/html/draft-ietf-opsawg-pcapng-06 | Draft spec | current | Capture file structure for evidence export | medium |
| SEI CERT C rules | https://cmu-sei.github.io/secure-coding-standards/sei-cert-c-coding-standard/rules/ | Standard | current | Coding rules for the review checklist | high |
| MISRA C:2023 | https://misra.org.uk/product/misra-c2023/ | Standard | 2023 | Subset decision and rationale | medium |

Additional tracker sources used in files 05 to 09: Marauder #1696 (EAPOL preservation), #1622, #1624, #1655, #1690, #1694, #567; Bruce #3099, #3103, #3144, #3148, #3157, #3165; Flipper #4485, #4526, #4531, #4543, #4544; Momentum #564, #599; Unleashed #1199, #1206, #1235, #1236, #1238, #1241, #1252; Ghost #117. All were listed with URLs in the phase 1 ledger above or in the teardown.

## Deception (file 11)

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| Han, Kheir, Balzarotti, Deception Techniques in Computer Security: A Research Perspective (ACM CSUR 51(4)) | https://www.s3.eurecom.fr/docs/csur18_deception.pdf | Peer-reviewed survey, full text PDF | 2018 | Field taxonomy; the evaluation gap | high |
| ACM DL record for the same paper | https://dl.acm.org/doi/10.1145/3214305 | Publisher record | 2018-07-25 | Venue, volume, DOI | high |
| Almeshekah, Spafford, Planning and Integrating Deception into Computer Security Defenses (NSPW 2014) | https://www.nspw.org/papers/2014/nspw2014-almeshekah.pdf | Peer-reviewed workshop paper, PDF | 2014 | Dissimulation and simulation; dazzling, mimicking, inventing, decoying | high |
| Heckman, Stech, Schmoker, Thomas, Denial and Deception in Cyber Defense (IEEE Computer 48(4):36-44) | https://doi.org/10.1109/mc.2015.104 | Peer-reviewed article, DOI | 2015 | Denial versus deception; deception as a plan about adversary belief | medium |
| Heckman et al., Cyber Denial, Deception and Counter Deception | https://link.springer.com/book/10.1007/978-3-319-25133-2 | Book, Springer | 2015 | Framework plus the counter-deception half | medium |
| Jajodia et al. (eds), Cyber Deception: Building the Scientific Foundation | https://link.springer.com/book/9783319326979 | Edited book, Springer | 2016 | Academic models of deception and decoy placement | medium |
| Juels, Rivest, Honeywords: Making Password-Cracking Detectable (CCS 2013) | https://people.csail.mit.edu/rivest/pubs/JR13.pdf | Peer-reviewed paper, PDF | 2013 | Honeywords and the honeychecker | high |
| Provos, A Virtual Honeypot Framework (USENIX Security 2004) | https://www.usenix.org/conference/13th-usenix-security-symposium/virtual-honeypot-framework | Peer-reviewed paper, abstract page | 2004 | What a decoy network is for; monitoring cost | high |
| Bowen, Salem, Keromytis, Stolfo, Decoy Document Deployment for Effective Masquerade Attack Detection (DIMVA 2011) | https://ids.cs.columbia.edu/sites/default/files/Dimva_2011_final.pdf | Peer-reviewed paper, PDF | 2011 | Decoys as a detection mechanism for impersonation | high |
| Srinivasa, Pedersen, Vasilomanolakis, Towards systematic honeytoken fingerprinting (SIN 2020) | https://mvasiloma.com/wp-content/uploads/2020/11/honeytokens_sinconf_2020.pdf | Peer-reviewed paper, PDF | 2020 | Honeytokens can be fingerprinted and avoided | high |
| ACM DL record for the same paper | https://dl.acm.org/doi/10.1145/3433174.3433599 | Publisher record | 2020 | DOI | high |
| Agarwal, Biswas, Nandi, An Efficient Scheme to Detect Evil Twin Rogue Access Point Attack in 802.11 Wi-Fi Networks (IJWIN 25(2):130-145) | https://cris.bgu.ac.il/en/publications/an-efficient-scheme-to-detect-evil-twin-rogue-access-point-attack/ | Peer-reviewed article, institutional record | 2018-06-01 | Evil twin detection basis | high |
| Hancke, A Practical Relay Attack on ISO 14443 Proximity Cards | https://rfidblog.org.uk/hancke-rfidrelay.pdf | Technical report, PDF | n/a | Relay attacks and distance bounding | medium |
| Humphreys et al., Assessing the Spoofing Threat: Development of a Portable GPS Civilian Spoofer (ION GNSS 2008) | https://radionavlab.ae.utexas.edu/images/stories/files/papers/ion2008r01_for_distributionW.pdf | Conference paper, PDF | 2008 | Civil GNSS spoofing | high |
| Bell, Whaley, Cheating and Deception | https://www.routledge.com/Cheating-and-Deception/Bell/p/book/9780887388682 | Book, Routledge | 1982, reissued 1991 | Dissimulation and simulation model | medium |
| Mitnick, Simon, The Art of Deception | https://www.wiley.com/en-us/The+Art+of+Deception:+Controlling+the+Human+Element+of+Security-p-9780471237129 | Book, Wiley | 2002 | Human-element attack narratives | medium |
| Mitnick, Simon, The Art of Intrusion | https://www.wiley.com/en-us/The+Art+of+Intrusion%3A+The+Real+Stories+Behind+the+Exploits+of+Hackers%2C+Intruders+and+Deceivers-p-9780764569593 | Book, Wiley | 2005 | How intrusions unfold, including the human steps | medium |
| Hadnagy, Social Engineering: The Science of Human Hacking, 2nd edition | https://www.wiley.com/en-us/social-engineering-the-science-of-human-hacking-2nd-edition-p-9781119433385 | Book, Wiley | 2018 | Practitioner checklist of human techniques | medium |
| Spitzner, Honeypots: Tracking Hackers | https://www.informit.com/store/honeypots-tracking-hackers-9780321108951 | Book, Addison-Wesley | 2002-09-10 | Honeypot vocabulary | medium |
| NIST SP 800-115, Technical Guide to Information Security Testing and Assessment | https://nvlpubs.nist.gov/nistpubs/legacy/sp/nistspecialpublication800-115.pdf | Standard, PDF | 2008-09 | Section 6.6 legal considerations; Appendix B rules-of-engagement template | high |
| NIST SP 800-115, CSRC record | https://csrc.nist.gov/pubs/sp/800/115/final | Standard record | 2008-09-30 | Publication metadata | high |
| PTES, Pre-engagement | http://www.pentest-standard.org/index.php/Pre-engagement | Community standard | n/a | Scoping, legal considerations, scope creep | medium |
| PTES, Technical Guidelines | http://www.pentest-standard.org/index.php/PTES_Technical_Guidelines | Community standard | n/a | Assessment phases | medium |
| MITRE ATT&CK T1566 Phishing | https://attack.mitre.org/techniques/T1566/ | Technique taxonomy | current | Phishing and its sub-techniques | high |
| MITRE ATT&CK T1598 Phishing for Information | https://attack.mitre.org/techniques/T1598/ | Technique taxonomy | current | Information-gathering phishing | high |
| MITRE ATT&CK T1557 Adversary-in-the-Middle | https://attack.mitre.org/techniques/T1557/ | Technique taxonomy | current | AiTM and its sub-techniques | high |
| MITRE ATT&CK T1036 Masquerading | https://attack.mitre.org/techniques/T1036/ | Technique taxonomy | current | Masquerading and its sub-techniques | high |
| MITRE ATT&CK T1200 Hardware Additions | https://attack.mitre.org/techniques/T1200/ | Technique taxonomy | current | Rogue hardware as an initial-access vector | high |
| Egypt, Law No. 175 of 2018 on Combating Information Technology Crimes (English translation, Andersen Egypt) | https://eg.andersen.com/wp-content/uploads/2025/06/Law-No.-175-of-2018-Concerning-Information-Technology-Crimes.pdf | Statute, translation PDF | 2018 | Arts 14, 15, 16, 21, 22, 23, 24, 27 | high for the translation, medium for reliance on it |
| 18 U.S.C. section 1030 | https://www.law.cornell.edu/uscode/text/18/1030 | Statute | current | Unauthorized access and exceeding authorized access | high |
| 18 U.S.C. section 1343 | https://www.law.cornell.edu/uscode/text/18/1343 | Statute | current | Wire fraud | high |
| Computer Misuse Act 1990 | https://www.legislation.gov.uk/ukpga/1990/18 | Statute | 1990 | Sections 1 to 3 | high |
| Budapest Convention on Cybercrime | https://www.coe.int/en/web/cybercrime/the-budapest-convention | Treaty | 2001 | Cross-border cooperation on the offences above | high |

## Applied layer (files 12 to 16)

Sources added with the implementation files. Issue URLs for Bruce, Marauder, Ghost ESP and the Flipper line are already in the phase 1 sections above and are not repeated here.

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| ESP-IDF v5.5.6 Wi-Fi API reference (promiscuous mode, esp_wifi_80211_tx) | https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/network/esp_wifi.html | Vendor API reference | v5.5.6 | Supported raw-transmit frame types; promiscuous RX and filters | high |
| ESP-IDF v5.5.6 RF Coexistence | https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-guides/coexist.html | Vendor guide | v5.5.6 | Single 2.4 GHz module shared by Wi-Fi and BLE in time slices | high |
| TI CC1101 datasheet (Rev. I) | https://www.ti.com/lit/ds/symlink/cc1101.pdf | Vendor datasheet | Rev. I | Sub-GHz bands, modulations, data rates | high |
| Eisenbarth et al., On the Power of Power Analysis in the Real World: A Complete Break of the KeeLoq Code Hopping Scheme | https://iacr.org/archive/crypto2008/51570204/51570204.pdf | Peer-reviewed paper, PDF | 2008 | Rolling-code break needs power traces and the manufacturer key; not replay | high |
| Vanhoef et al., Why MAC Address Randomization is not Enough | https://papers.mathyvanhoef.com/asiaccs2016.pdf | Peer-reviewed paper, PDF | 2016 | Addresses are not identities; tracking via information elements | high |
| Nohl, Lell, BadUSB: On accessories that turn evil (Black Hat 2014) | https://srlabs.de/_app/immutable/assets/SRLabs-BadUSB-BlackHat-v1.rrIaiEqs.pdf | Vendor research talk, slides | 2014 | Device firmware reprogramming to change device class | medium |
| Nicho, Sabry, Bypassing Multiple Security Layers Using Malicious USB Human Interface Device | https://www.scitepress.org/Papers/2023/116771/116771.pdf | Peer-reviewed paper, PDF | 2023 | HID payloads bypass OS, group policy and AV controls in a lab | high |
| Raspberry Pi secure boot documentation (usbboot) | https://github.com/raspberrypi/usbboot/blob/master/docs/secure-boot.md | Vendor documentation | current | OTP fuses, counter-signed bootsys on Pi 5, kernel verification with the customer RSA key | high |
| systemd.exec(5) | https://www.freedesktop.org/software/systemd/man/latest/systemd.exec.html | Manual page | current | Sandboxing directives for the unprivileged services | high |
| RFC 3161, Internet X.509 PKI Time-Stamp Protocol | https://www.rfc-editor.org/rfc/rfc3161 | Standard | 2001 | Third-party time attestation for evidence anchoring | high |
| Schneier, Kelsey, Secure Audit Logs to Support Computer Forensics | https://www.schneier.com/academic/archives/1999/05/secure_audit_logs_to.html | Peer-reviewed paper, record | 1999 | Forward integrity for the audit chain | high |
| NIST SP 800-92, Guide to Computer Security Log Management | https://csrc.nist.gov/pubs/sp/800/92/final | Standard | 2006 | What a log must contain to be useful later | high |
| NIST SP 800-88 Rev. 1, Guidelines for Media Sanitization | https://csrc.nist.gov/pubs/sp/800/88/r1/final | Standard | 2014 | Clear, purge, destroy; cryptographic erase as the defensible reset | high |

## Defect register (file 17)

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| ESP32-S3 Chip Errata summary | https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32s3/02-errata-summary/index.html | Vendor errata | current | Errata affecting v0.0 to v0.2, including CACHE-126, USBOTG-4289, LCD-239, ANALOG-160 | high |
| ESP32-S3 Chip Errata descriptions | https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32s3/03-errata-description/index.html | Vendor errata | current | Description and workaround per errata | high |
| Espressif advisory AR2026-002, PSRAM stability on ESP32-C5 and ESP32-C61 | https://documentation.espressif.com/AR2026-002_Bug_Advisory_for_System_Stability_Issues_When_Using_PSRAM_on_ESP32-C5_and_ESP32-C61_EN.html | Vendor advisory | 2026 | PSRAM boot-loop advisory for C5 and C61 boards | high |
| ESP32 Marauder issue 1515, deauth fails with ESP_ERR_INVALID_ARG | https://github.com/justcallmekoko/ESP32Marauder/issues/1515 | Project tracker | v1.15.1 | esp_wifi_80211_tx rejects a 26-byte deauth frame while beacon and scan work | medium |
| esp-idf issue 4359, action frames not allowed though documented | https://github.com/espressif/esp-idf/issues/4359 | Project tracker | 2019 | Documentation versus implementation gap on raw transmit frame types | medium |
| esp-idf issue 1755, promiscuous capture guidance | https://github.com/espressif/esp-idf/issues/1755 | Project tracker | 2018 | Callback must not do work or it blocks the receive buffer | medium |
| esp-idf issue 8823, some packets cannot be captured in sniffer mode | https://github.com/espressif/esp-idf/issues/8823 | Project tracker | 2022 | Sniffer mode misses some frames | medium |

## Authorisation and licensing (file 18)

| Source | URL | Type | Date | Supports | Conf |
| --- | --- | --- | --- | --- | --- |
| Law 175 of 2018, anti-cyber and information technology crimes (Arabic text) | https://www.fra.gov.eg/wp-content/uploads/2025/01/%D9%82%D8%A7%D9%86%D9%88%D9%86-%D8%B1%D9%82%D9%85-175-%D9%84%D8%B3%D9%86%D8%A9-2018-%D8%A8%D8%AA%D8%A7%D8%B1%D9%8A%D8%AE-2018-08-14.pdf | Primary law | 2018 | Arts 1, 14 to 17, 21 to 24, 27 | high |
| Telecommunication Regulation Law 10 of 2003, NTRA English translation | https://sherloc.unodc.org/cld/uploads/res/document/egy/2003/egypt_telecommunication_regulation_act_english_html/Egypt_Telecommunications_Act_English.pdf | Primary law (translation) | 2003 | Arts 44, 45, 48, 52, 55, 56, 64 | high |
| NTRA type approval service description | https://digital.tra.gov.eg/Landing/service/T301 | Regulator service page | current | What type approval certifies | high |
| NTRA type approval FAQ, March 2024 | https://digital.tra.gov.eg/Content/site/pages/faq/%D8%A7%D9%84%D8%A7%D8%B3%D8%A6%D9%84%D8%A9_%D8%A7%D9%84%D8%B4%D8%A7%D8%A6%D8%B9%D8%A9_%D8%B9%D9%86_%D8%A7%D8%B9%D8%AA%D9%85%D8%A7%D8%AF_%D9%86%D9%88%D8%B9_%D8%A3%D8%AC%D9%87%D8%B2%D8%A9_%D8%A7%D9%84%D8%A7%D8%AA%D8%B5%D8%A7%D9%84%D8%A7%D8%AA.pdf | Regulator FAQ | 2024-03 | Type approval is not an import permit; receive-only needs approval | high |
| NTRA regulatory rules for wireless devices and spectrum use | https://digital.tra.gov.eg/content/site/pages/licenses/New_Licenses_Terms_And_Conditions.pdf | Regulator rules | current | Licence terms, interception prohibition, sanctions table incl. confiscation | high |
| Egyptian Supreme Cybersecurity Council (ESCC), PM Decree 2259 of 2014 | https://www.escc.gov.eg/page1_1_en.html | Government body | 2014 | Council mandate: strategy, no licensing function | high |
| Egyptian Civil Code, Law 131 of 1948 (Arabic text) | https://portal.eta.gov.eg/sites/default/files/2024-10/law-131-1948.pdf | Primary law | 1948 | Arts 44, 46 (capacity), 106 (representation), 135, 136 (void object and cause) | high |
| FCC, Jammer Enforcement | https://www.fcc.gov/general/jammer-enforcement | Regulator | current | Jammers unlawful to operate, make, market, sell, import; no educational exception | high |
| 18 U.S.C. 2512, interception devices | https://www.law.cornell.edu/uscode/text/18/2512 | Primary law | current | Object-based offence, primarily useful test, provider and government exceptions | high |
| Wireless Telegraphy Act 2006, section 68 | https://www.legislation.gov.uk/ukpga/2006/36/section/68 | Primary law | 2006 | Deliberate interference offence, up to two years | high |
| Computer Misuse Act 1990, section 1 | https://www.legislation.gov.uk/ukpga/1990/18/section/1 | Primary law | 1990 | Unauthorised access offence | high |
| CPS guidance on the Computer Misuse Act | https://www.cps.gov.uk/prosecution-guidance/computer-misuse-act | Prosecutor guidance | current | Allison: authority is scope-bound, employer must define limits | medium |
| Hak5 Terms of Service | https://shop.hak5.org/pages/terms-of-service | Vendor terms | current | Tools for authorised auditing only; user responsible for local law | medium |
| Hak5 Code of Ethics | https://shop.hak5.org/pages/code-of-ethics | Vendor policy | current | Lawful conduct and customer policy as the standard | medium |
| Saudi NCA, cybersecurity services providers licensing | https://nca.gov.sa/en/services/cybersecurity-services-providers-licensing/ | Regulator | 2025 | Regional contrast: licensing of cybersecurity service providers exists | high |
| Digital Policy Alert, NTRA Regulatory Framework for Providing Cybersecurity Services | https://digitalpolicyalert.org/change/12355-regulatory-framework-for-providing-cybersecurity-services-in-egypt | Policy tracker | 2025-08-07 | Adopted 2024-06-01, grace to 2024-08-06, in force 2025-08-07 | medium |
| Legal 500, Egypt TMT country guide 2026 | https://www.legal500.com/guides/wp-content/uploads/sites/1/2026/08/EGYPT-TMT.pdf | Law firm guide | 2026 | Registration certificate required to provide cybersecurity services | medium |
| SOG, NTRA cybersecurity providers register buyer checklist | https://sog.eg/en/blog/ntra-cybersecurity-providers-register-egypt-buyer-checklist | Practitioner summary | 2026-10-20 | Levels, categories, individual accreditation, Annex 1 services, fees | low |

Unretrievable during this pass: the NTRA Regulatory Framework for Providing Cybersecurity Services itself. The NTRA pages hosting it returned 404 to the fetcher and to a browser session on 2026-12-07, so the framework is cited through the three secondary sources above and marked `[unconfirmed]` in file 18.

## Link-check exceptions, phase 2

| URL | Code | Why it is still in the dossier |
| --- | --- | --- |
| https://standards.ieee.org/ieee/1036/3736/ | 403 | IEEE blocks scripted requests. The standard number and title are verifiable through any library catalogue; the claim drawn from it is the existence of protected management frames, which is also documented by the WPA3 specification cited next to it. |
| https://doi.org/10.1109/mc.2015.104 | NO_CONTENT_RETURNED | The DOI resolver returns nothing to scripted requests. Title, venue, volume and pages (IEEE Computer 48(4):36-44, 2015) are confirmed by the search metadata cited with it, and the same framework is in the Springer book by the same lead author, which was read. |
| https://doi.org/10.1007/s10776-018-0396-1 | NO_CONTENT_RETURNED | Same resolver behaviour. The article is cited through the authors institution record instead, which was fetched and carries title, authors, journal, volume, issue, pages and the DOI. |
