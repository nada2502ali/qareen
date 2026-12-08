# Qareen research dossier

Research date: 2026-12-07. Written for the Qareen firmware team.

This folder is the evidence base behind our security and reliability decisions. It is not marketing and it is not a feature list. It is what the standards say, what the other firmware projects actually got wrong, and what we are changing because of it.

## What is in here

| File | What it answers |
| --- | --- |
| `01-security-foundations.md` | Which standards and papers apply to a handheld multi-radio security device, and what they require: threat model, key storage, secure boot, flash encryption, OTA signing and rollback, permission models, evidence integrity, and the crypto that matters in practice. |
| `02-comparative-teardown.md` | Bruce, ESP32 Marauder, Ghost ESP, and the Flipper firmware line (official, Momentum, Unleashed): how each is built, what it gets right, and the concrete failures with issue numbers, dates and links. |
| `03-non-english-sources.md` | Russian, Chinese, and Spanish sources that add something the English coverage misses, including one case where the English coverage got the story wrong. |
| `04-lessons.md` | Every finding turned into a decision: do this, avoid that, test this way. Items that change the current plan are marked `[CHANGES-PLAN]`. |
| `sources.md` | Source ledger: title, URL, type, date, what it supports, confidence. |
| `05-update-and-evidence-crypto.md` | Design-grade: primitives and parameters for the update chain and the evidence chain, what the ESP32-S3 gives us in hardware, documented fault-injection weaknesses and the mitigations that exist, and the alternatives rejected. |
| `06-key-provisioning-lifecycle.md` | The provisioning runbook: key inventory, fuse order, the provisioning database, every failure mode with a response, the device identity state machine, revocation, and what an attacker with the device in hand can and cannot do. |
| `07-threat-model-three-pillars.md` | A claim register per feature across the offensive pillar, the defensive pillar and the platform: what each really achieves, what it does not, the exact screen text, and the test that proves it. |
| `08-defence-fundamentals-handheld.md` | Single-radio physics, deauth and rogue-AP detection with their false positives and false negatives, what passive monitoring can conclude, and the evidence package a defender can hand over. |
| `09-embedded-c-hardening.md` | Build gates, memory and concurrency rules, parser checklist, host-side fuzzing in CI, and a review checklist written from the actual bugs in this product class. |
| `10-verified-platform-facts.md` | The six `[verify]` items left open by files 05 to 09, answered against the pinned tree (ESP-IDF v5.5.6, `esp32s3`, Mbed TLS 3.6.7) with symbol names and line numbers, and the items no source settles left open rather than guessed. |
| `11-deception-attack-and-defence.md` | Deception as an attack technique and as a defence: the machine and human taxonomies with what each technique depends on and what defeats it, which parts could become a device feature and which we refuse to build, the defensive use of honeypots, honeywords, decoys and honeytokens, and where authorized testing ends and fraud begins, including the Egyptian statute that constrains it. |
| `12-offensive-pillar-implementation.md` | The offensive pillar at the level the silicon permits: what the S3 radio, the raw-transmit API, the CC1101 and the USB stack can actually do, technique by technique, with the defender's view, the evidence left, the authorisation needed, the exact on-screen claim string, and the refusals with reasons. |
| `13-defensive-pillar-implementation.md` | The defensive pillar at implementation depth: the arithmetic of what one radio observes per dwell and per channel plan, the rule set with thresholds and false positive sources, the parser contract, and the evidence package at the level a third party can rely on. |
| `14-device-security-engineering.md` | The device itself: an authorisation model a terminal or plugin cannot bypass, a tamper-evident audit record with forward integrity, what a factory reset must and must not destroy, and the threat of the device in someone else's hands. |
| `15-capability-failure-modes.md` | Capability by capability, the way it has already failed in Bruce, Marauder, Ghost ESP and the Flipper line, with the issue, and the design change here that prevents the same failure. |
| `16-applied-reading-list.md` | The reading list per area: what each source is good for and where it is dated, with the papers read in this work marked as such and an honest statement about the books. |
| `17-defect-register.md` | The defect list: 36 defects (6 blocker, 12 high, 12 medium, 6 low) with evidence and fix, 7 silicon errata that land on our exact features, and 5 process defects observed in this project today. |
| `18-egypt-authorisation-and-licensing.md` | What a person in Egypt can and cannot be licensed to do around security hardware: Law 175/2018 articles, Law 10/2003 radio equipment, the NTRA cybersecurity services framework, what a pentest contract reaches, and the comparative tool-versus-jammer line. |
| `19-defence-detection.md` | The defensive detector set as built: each rule with its window, threshold, confidence word and known false positives, what a finding carries, the claim rows, the host vectors, and a review of the design that attacks it before any code is written. |

## Method

- Every claim about a specific failure is anchored to a primary source: a GitHub issue in the project's own tracker, a vendor security advisory, a CVE record, a paper, or the project's own documentation. Issue numbers and dates are given so anyone can re-check them.
- Every external URL in this folder was fetched during this research, except where a row says `search-only`. A `search-only` row means the page was seen in search results and not read end to end, so its claims are not load-bearing.
- Nothing here is quoted from memory. Where a number, date, or CVE id appears, it came from the page cited next to it.
- Where we could not verify something, the text says so instead of filling the gap. The main open items are listed at the end of this file.

## What we could not verify

- **The private repo did not exist when this research ran.** the Qareen repository had three repos on 2026-12-07 and no Qareen repo, so the spec used here is the v1.0 document the owner sent, read verbatim. The repo now exists as `github.com/the Qareen repository/qareen` (private, same owner), and where this dossier and the code disagree, the code and `docs/DECISIONS.md` are the record. Section references below are to the v1.0 spec's numbering.
- **Momentum's PIN lock report (#599)** was closed with no public technical detail in the issue body, and we found no public advisory. We can say a bypass was reported and that a later commit adds "always autolock if pin set". We cannot say the class of bug is fixed.
- **Momentum's EMV loader heap overflow (#553)** is still open and was reported through a public issue because the project had no private channel at the time. The overflow itself is the reporter's claim; it is credible and detailed but not independently reproduced here.
- **Bruce and Marauder bricking reports** are user reports in the projects' own trackers. They show the failure mode and the recovery cost. They do not prove a firmware defect in every case: one Bruce report was closed by a maintainer as a bad USB cable.
- **Reddit threads** were seen in search results and are not used as evidence for any claim here.

## How to use this

Start with `04-lessons.md`. It is the only file that tells you what to do. The other three exist so you can check the reasoning and so the next person does not have to redo the reading.
