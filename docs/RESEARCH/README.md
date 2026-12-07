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

## Method

- Every claim about a specific failure is anchored to a primary source: a GitHub issue in the project's own tracker, a vendor security advisory, a CVE record, a paper, or the project's own documentation. Issue numbers and dates are given so anyone can re-check them.
- Every external URL in this folder was fetched during this research, except where a row says `search-only`. A `search-only` row means the page was seen in search results and not read end to end, so its claims are not load-bearing.
- Nothing here is quoted from memory. Where a number, date, or CVE id appears, it came from the page cited next to it.
- Where we could not verify something, the text says so instead of filling the gap. The main open items are listed at the end of this file.

## What we could not verify

- **The private repo did not exist when this research ran.** `nada2502ali` had three repos on 2026-12-07 (`ramad-game`, `newton`, `Gym-Management-System`) and no Qareen repo, so the spec used here is the v1.0 document the owner sent, read verbatim, and the plan is whatever `DECISIONS.md` ends up saying. Section references below are to the v1.0 spec's numbering.
- **Momentum's PIN lock report (#599)** was closed with no public technical detail in the issue body, and we found no public advisory. We can say a bypass was reported and that a later commit adds "always autolock if pin set". We cannot say the class of bug is fixed.
- **Momentum's EMV loader heap overflow (#553)** is still open and was reported through a public issue because the project had no private channel at the time. The overflow itself is the reporter's claim; it is credible and detailed but not independently reproduced here.
- **Bruce and Marauder bricking reports** are user reports in the projects' own trackers. They show the failure mode and the recovery cost. They do not prove a firmware defect in every case: one Bruce report was closed by a maintainer as a bad USB cable.
- **Reddit threads** were seen in search results and are not used as evidence for any claim here.

## How to use this

Start with `04-lessons.md`. It is the only file that tells you what to do. The other three exist so you can check the reasoning and so the next person does not have to redo the reading.
