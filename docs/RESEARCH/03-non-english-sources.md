# 3. Non-English sources

The owner asked specifically for Russian and Chinese material, plus anything that gets out of the English-language bubble. This file is what that turned up: sources that add something the English coverage does not have, and one case where the English coverage got the story wrong.

Every item was fetched and read during this research. Titles are given in the original language with an English gloss.

---

## 3.1 Russian

Russian-language material on this hardware is strong in two places: ESP32 hardware attacks, and honest field reporting on what a Flipper is actually like to use on a job.

### The two-year field review by a pentest team

**"Flipper Zero — мнение пентестера после двух лет «полевой» эксплуатации"** (A pentester's opinion after two years of field use), Habr, Bastion company blog. https://habr.com/ru/companies/bastion/articles/820279/

What it adds that the English reviews do not:

- **What field operators actually value**: cloning physical access cards on site, where the device must work on the first try in front of a client. The author describes cloning RFID and NFC credentials during engagements and says that for physical pentests in Russian conditions, the device's capability was enough in roughly 99% of the cases they met. That is a field claim, not a measurement, but it tells us which capability users are buying: reliability of cloning, not a feature list.
- **Regional restrictions are seen as a defect to be removed**, not a safety feature. The author switched to Unleashed specifically because it removes regional restrictions and adds a frequency analyser and extra Mifare Classic keys. Any region-locking we implement will be treated as an obstacle by exactly the users we want, so it needs to be honest, visible, and tied to a country profile rather than hidden.
- **Community fix latency is part of the product**: the author says real bugs are usually fixed by the firmware developers within a couple of weeks when reported with a reproducible description. That is a support promise we would have to match, and it argues for a public issue tracker with real triage.
- **Legal exposure is a real operational concern**, discussed openly in the article, including the observation that the team's devices never raised questions with law enforcement. For us this is a design input: an audit log of what the device did, and in whose authorised scope, is a feature, not paperwork.

### The Sub-GHz antenna reality check

**"Sub-GHz во Flipper Zero и бесконечное множество внешних модулей"** (Sub-GHz on Flipper Zero and the endless world of external modules), Habr. https://habr.com/ru/articles/795253/

What it adds:

- The internal radio is a CC1101 with an internal antenna, and the authors measured the practical receive and transmit range of that internal antenna, then repeated the measurement with an external module built on the same chip with a properly tuned antenna. The gain comes from the antenna and matching, not from the chip.
- A blunt correction that the "CC1101 module" everyone sells is named after the IC, not the module, and the board in question is an E07-M1101D-SMA. Useful for our BOM and for our documentation honesty.
- The community path to better RF is an external module on the GPIO header with a real antenna. This is exactly the modular expansion our spec calls for, and it confirms the RF Lab needs antenna profiles, calibration state, and a per-module capability record rather than a single "Sub-GHz" feature flag.

### ESP32 hardware attacks, explained in Russian and in depth

**"Как найти и потерять бэкдор в ESP32"** (How to find and lose a backdoor in ESP32), Habr, Bastion, 2025-05-15. https://habr.com/ru/companies/bastion/articles/907362/

This is the best technical explanation of the CVE-2025-27840 story that we found in any language, better than most English coverage:

- It walks the Bluetooth Host/Controller split, the HCI packet header format, the OGF/OCF opcode split, and how the researchers located the command dispatch table (`hci_cmd_desc_root_tab`) and found that the last entry covers OGF `0x3F`, the range the Bluetooth spec reserves for vendor commands.
- It states the finding plainly: 29 undocumented commands in that group, giving memory read and write, MAC address changes, and flash control.
- It gives the timeline: CVE-2025-27840 assigned 8 March 2025, Espressif's public comment on 10 March explaining that these are engineering commands not remotely reachable on their own, and the media cycle collapsing afterwards.

**"В Bluetooth-чипе ESP32 от Espressif нашли недокументированные команды"**, Habr, 2025-03-09. https://habr.com/ru/articles/889248/ is the same week's news framing, and is useful only as evidence of how the story travelled.

### A walkthrough of the 2020 secure boot bypass

**"Взлом ESP32 путём обхода Secure Boot и Flash Encryption (CVE-2020-13629)"**, Habr, RUVDS blog, 2020-10-05. https://habr.com/ru/companies/ruvds/articles/522080/

What it adds beyond the CVE id:

- The UART downloader lives in ROM and **cannot be disabled** on the ESP32 generation it discusses, which is the reason the download mode is a permanent attack surface rather than a fuse away.
- The attack uses fault injection plus the fact that SRAM contents survive a warm reset, to get code running and then to flip the OTP bit `DISABLE_DL_DECRYPT` that controls transparent decryption of flash.
- The practical conclusion, stated in the article: if you do not take additional measures, the permanent availability of the ROM downloader makes the security features largely decorative against a physical attacker.

That is the clearest short argument for why our threat model cannot treat "secure boot enabled" as a property of the device without also considering who can touch it.

### Rolling codes and grabbers, in Russian

**"Устройство дублирует радиоключи почти всех автомобилей"**, Xaker, 2015, on RollJam. https://xakep.ru/2015/08/07/rolljam/

- Explains the mechanism concretely: two radios, one to jam the receiver so the owner presses the button again, one to capture the first (still valid, not yet used) code, then replay it later. It names the affected families (KeeLoq-based remotes and High Security Rolling Code) and notes garage doors using the same scheme.

**"Funkspiel - радиоигра. Код-граббер и защита от него"**, ohranki.ru. https://ohranki.ru/index.php?page=articles&part=grabber (search-only, not read end to end)

- A defence-oriented treatment of code grabbers, listed for the Russian vocabulary of the attack and the countermeasures. Not used for any claim in this dossier.

The takeaway from the Russian material as a whole: users in this market care about (1) whether the radio actually reaches and actually clones, (2) whether regional limits can be set honestly, (3) how fast bugs get fixed, and (4) legal exposure. None of those are in the English feature comparisons.

---

## 3.2 Chinese

Chinese material splits into academic work (which is genuinely useful), vendor advisories (same content as English, different framing), and tutorials.

### An academic survey of embedded firmware security analysis

**《嵌入式设备固件安全分析技术研究》** (Research on security analysis techniques for embedded device firmware), 于颖超 et al., 计算机学报 (Chinese Journal of Computers), Vol. 44 No. 5, May 2021. http://cjc.ict.ac.cn/online/onlinepaper/yyc-202159171541.pdf

What it adds:

- The premise is exactly our problem: as embedded devices proliferate and become interconnected, the analysis methods built for x86 and x86_64 platforms do not transfer, because firmware is built with different toolchains, runs without an OS or with an RTOS, and is usually analysed without source.
- It surveys the technique families (static analysis on firmware images, dynamic analysis with emulation, fuzzing, and the tooling around each) and the obstacles specific to firmware: packing, stripped symbols, hardware dependencies, and the difficulty of getting realistic execution without the board.

Why it matters for us: it is a map of the tooling we should adopt for our own code review and for analysing third-party firmware, written from a tradition that does not assume an ARM Cortex-A with Linux. The same techniques are how we would audit a `.sub` file or a plugin bundle.

### A Chinese countermeasure design for cloned vehicle remotes

**《抵抗物理克隆攻击的车载遥控门锁双因子认证协议》** (A two-factor authentication protocol for vehicle remote keyless entry resisting physical cloning attacks), 刘长庚 et al., 计算机应用 (Journal of Computer Applications), 2023, 43(11): 3375-3384. https://www.joca.cn/CN/10.11772/j.issn.1001-9081.2022111802

What it adds:

- It states the problem in the terms our Sub-GHz lab will meet: an attacker forges the RF signal from a remote key, or steals the key, extracts its secrets, and clones a working one.
- The proposed design uses a **physical unclonable function (PUF)** in the key plus a pseudonym/identifier scheme and server-side verification, and the paper's comparison table claims anti-replay and anti-physical-cloning properties that the schemes it compares against lack.
- The pattern is transferable to us in one direction: for anything we build that must resist cloning (an accessory, a paired controller, a case signing token), the secret must be bound to physics (PUF or per-device key in eFuse) and checked against a server, not stored as a file that can be copied.

### NFC relay attacks as an industrialised criminal service

**《警惕"NFC欺诈幽灵"：针对中国区用户的NFC中继攻击及恶意软件深度分析》** (Beware the "NFC fraud ghost": deep analysis of NFC relay attacks and malware targeting users in China), 安全内参 (secrss), reporting 启明星辰 ADLab research, January 2026. https://www.secrss.com/articles/87289

What it adds that English coverage of relay attacks rarely does:

- It documents an actual **malware-as-a-service ecosystem** for NFC relay: a sample that captures card APDU traffic on the victim's phone ("sending end"), routes it through a C2 server in real time, and replays it on a second phone using Android HCE ("receiving end") so the POS terminal cannot tell.
- Concrete ecosystem details: 76 samples in the family, several competing MaaS brands, and a client UI localised into Simplified Chinese with renamed modes.
- The relay completes in milliseconds and the terminal cannot distinguish it, which is the point: a relay defence that relies on the terminal noticing is not a defence.

Why it matters for us: our NFC lab should never be able to become one end of a relay by accident, and our defensive mode should be able to flag the conditions (unexpected reader, unusual transaction timing, reader identity mismatch) that a relay produces. It also means "card emulation" features need a threat model, not just a UI.

### Tutorials and community reality

- **《Flipper Zero 入门到升华（一）》**, FreeBuf, 2023-11-30. https://www.freebuf.com/sectool/385317.html A Chinese introduction that states two facts worth keeping in our onboarding: the device ships with no onboard storage and needs an SD card to work normally, and flashing other people's firmware is treated as the normal way to use the device.
- **《Day 08 Flipper Zero 介紹、購買及使用經驗分享》**, iThome Ironman series, 2024-09-22 (Traditional Chinese). https://ithelp.ithome.com.tw/articles/10356034. A purchase and use experience write-up, useful for what a new buyer is confused about.
- **《【教程】Flipper Zero固件的选择、更新、避坑以及救砖》** (Tutorial: choosing, updating, avoiding pitfalls, and unbricking Flipper Zero firmware), bilibili. https://www.bilibili.com/video/BV1m6421Z747/ The existence of a popular tutorial whose title includes "unbricking" is itself the finding: bricking is common enough to be a content category.

### Espressif's Chinese advisories

The same security advisories exist in Chinese with the same content, which matters for one practical reason: our users and contributors who read Chinese will find them, and our documentation should link them rather than pretend the English page is the only one.

- AR2023-005 (EMFI bypass of secure boot and flash encryption), Chinese: https://documentation.espressif.com/AR2023-005%20%E6%9C%89%E5%85%B3%E5%88%A9%E7%94%A8%20EMFI%20%E7%BB%95%E8%BF%87%E5%AE%89%E5%85%A8%E5%90%AF%E5%8A%A8%E5%92%8C%20flash%20%E5%8A%A0%E5%AF%86%E7%9A%84%E5%AE%89%E5%85%A8%E5%85%AC%E5%91%8A%20CN.html
- AR2023-007 (CPA plus fault injection on ESP32-C3/C6): https://documentation.espressif.com/AR2023-007%20%E5%85%B3%E4%BA%8E%E4%BD%BF%E7%94%A8%20CPA%20%E5%92%8C%20FI%20%E6%94%BB%E5%87%BB%E7%BB%95%E8%BF%87%20ESP32-C3%20%E5%92%8C%20ESP32-C6%20%E5%AE%89%E5%85%A8%E5%90%AF%E5%8A%A8%E5%8F%8A%20flash%20%E5%8A%A0%E5%AF%86%E7%9A%84%E5%AE%89%E5%85%A8%E5%85%AC%E5%91%8A%20CN.html
- CVE-2019-17391 (fault injection and eFuse protections): https://www.espressif.com/zh-hans/news/Security_Advisory_Concerning_Fault_Injection_and_eFuse_Protections

---

## 3.3 Spanish, and the case where English coverage got it wrong

The ESP32 "backdoor" story is worth keeping as a lesson in sourcing. The original research was published by Tarlogic, a Spanish firm ([tarlogic.com](https://www.tarlogic.com/blog/esp32-hidden-hci-vendor-commands/)), and the "backdoor in a billion devices" framing travelled faster than the technical detail. Espressif's own response notes that the original press release was **factually corrected to remove the "backdoor" designation** ([espressif.com response](https://www.espressif.com/en/news/response_esp32_bluetooth)).

The technical substance stands: 29 undocumented vendor HCI commands, CVE-2025-27840, memory read and write from the controller. What does not stand is the word backdoor as an established fact. Our dossier records the capability, the CVE, both sides, and refuses the label.

The lesson for the team: when a security claim about a part we depend on is load-bearing for a design decision, go to the original-language source and to the vendor's response, not to the aggregation.

---

## 3.4 What this material does not give us

- **No Russian or Chinese source we found documents a device in our exact class** (a Pi-class host plus an MCU co-processor with a unified UI). The closest analogues are Flipper field reports and Chinese academic work on firmware analysis. We should not pretend otherwise.
- **Chinese sources on RF legality** are mostly regulatory notices rather than engineering guidance, and we did not verify the current Chinese rules on Sub-GHz transmission. If we ship to China, that is a separate legal research task with a current primary source.
- **Russian sources on ESP32 attacks** are excellent on the hardware side and thin on the firmware-side update and rollback questions, where the English documentation is better.
