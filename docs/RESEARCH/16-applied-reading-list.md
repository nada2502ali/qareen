# 16 - The reading list that changes implementation decisions

Not a bibliography. Each entry is here because it changes a decision in this dossier, and each says what it is good for and where it is dated. Papers that were actually fetched and read for this work are marked **read here** with a link. Books are cited by title, author, publisher and year, with no URL, because I did not verify a publisher page for each one in this pass and I would rather give a citation you can find in any library than a link I invented.

**Read status, stated plainly.** In this pass I read the papers, standards and statutes linked below. I did not read the books in this pass; the descriptions come from their published scope and structure, and where a claim in this dossier depends on a book, the dossier says so. Nothing here is quoted from a book I have not read.

---

## 16.1 Radio and wireless, the layer the device lives in

| Source | What it is good for | Where it is dated or contested |
| --- | --- | --- |
| **IEEE 802.11-2020**, IEEE standard for wireless LAN | The authority for frame formats, the RSN information element, and protected management frames. When our parser and a blog disagree, this wins | Paywalled and enormous; read the clauses you need. The 802.11w amendment (2009) is where PMF came from, and it is folded into the base standard |
| Matthew Gast, *802.11 Wireless Networks: The Definitive Guide*, 2nd ed, O'Reilly, 2005 | The clearest explanation of beacons, probe requests, association and the management frame flow that our rules depend on | Predates 802.11n and everything after it. Frame basics are stable; rates, HT and VHT chapters are obsolete |
| Jon Edney and William Arbaugh, *Real 802.11 Security*, Addison-Wesley, 2003 | The RSN and 802.1X model explained from first principles, which is what makes a "security downgrade" finding meaningful | Predates PMF and WPA3 entirely. Use for the model, not for current configuration |
| Joshua Wright and Johnny Cache, *Hacking Exposed Wireless*, 3rd ed, McGraw-Hill, 2015 | The practical view of what attacks actually work, written by people who ran them | Pre-WPA3. Some tooling references are dead. Useful for the attacker's-eye framing, not for current defence |
| **Bluetooth Core Specification**, Bluetooth SIG | The authority for advertising, scanning, privacy addresses and connection setup | Very large, revised often. Cite the version you used; ours should be pinned |
| Naresh Gupta, *Inside Bluetooth Low Energy*, 2nd ed, Artech House, 2016 | The readable path into BLE's advertising and connection model | Predates Bluetooth 5.2 features; the fundamentals hold |
| **CC1101 datasheet**, Texas Instruments ([datasheet](https://www.ti.com/lit/ds/symlink/cc1101.pdf)) | **read here.** The bands, modulations and data rates are the hardware ceiling for every sub-GHz claim we make | It says nothing about protocols. Everything above the bit layer is our problem |
| Craig Smith, *The Car Hacker's Handbook*, No Starch, 2016 | The best accessible explanation of why fixed-code and rolling-code remotes behave differently, in the context where it matters | Automotive-focused, and some of the tooling is Windows-only and old |
| Finkenzeller, *RFID Handbook*, 3rd ed, Wiley, 2010 | The reference for contactless card physics, modulation and anticollision, which is what "why does this reader reject our emulation" comes down to | Dense, and the security chapters are thinner than the physics |
| Garcia et al., *Dismantling MIFARE Classic*, ESORICS 2008 ([PDF](https://www.cs.ru.nl/~rverdult/Dismantling_MIFARE_Classic-ESORICS_2008.pdf)) | **read here.** The canonical demonstration that a card's own cipher was the weakness, and what cloning a Classic card involves | 2008; Classic is legacy, but the lesson about UID versus authentication is permanent |
| Eisenbarth et al., *On the Power of Power Analysis in the Real World*, CRYPTO 2008 ([PDF](https://iacr.org/archive/crypto2008/51570204/51570204.pdf)) | **read here.** Why "rolling code is broken" is true in a lab and false for a handheld: it needs power traces on the transmitter | Requires physical possession of a transmitter. Do not let anyone compress this into "we can clone rolling codes" |
| Vanhoef et al., *Why MAC Address Randomization is not Enough*, AsiaCCS 2016 ([PDF](https://papers.mathyvanhoef.com/asiaccs2016.pdf)) | **read here.** The precise reasons a device address is not an identity, which is the line between our inventory feature and a tracking product | Wi-Fi specific. BLE has its own privacy design, and the same conclusion applies with different mechanics |

## 16.2 Detection and monitoring

| Source | What it is good for | Where it is dated or contested |
| --- | --- | --- |
| NIST SP 800-153, *Guidelines for Securing Wireless Local Area Networks* ([CSRC](https://csrc.nist.gov/pubs/sp/800/153/final)) | The organisational model for monitoring your own WLAN, which is the frame our defensive pillar belongs in | Written for enterprises with a controller and a policy, not for a handheld |
| NIST SP 800-115, *Technical Guide to Information Security Testing and Assessment* ([PDF](https://nvlpubs.nist.gov/nistpubs/legacy/sp/nistspecialpublication800-115.pdf)) | Section 6.6 and Appendix B are the practical rules-of-engagement backbone | 2008; the ROE template has aged well, the tooling chapters have not |
| Richard Bejtlich, *The Practice of Network Security Monitoring*, No Starch, 2013 | The mindset that makes a monitoring product honest: coverage, visibility, and the difference between an alert and an incident | Tooling is dated. The thinking is not |
| Michael Collins, *Network Security Through Data Analysis*, 2nd ed, O'Reilly, 2017 | The best treatment of thresholds, false positive rates and why a detector needs a measurement discipline | Enterprise data volumes; our single-radio case is a special case of the same arithmetic |
| Chris Sanders and Jason Smith, *Applied Network Security Monitoring*, Syngress, 2013 | Practical detection engineering, including how to write a rule that someone else can review | Dated tooling, sound method |
| NIST SP 800-92, *Guide to Computer Security Log Management* ([CSRC](https://csrc.nist.gov/pubs/sp/800/92/final)) | What a log has to contain to be useful later, which is the requirement behind our audit record | Generic; the wireless specifics are ours |

## 16.3 Device and system security

| Source | What it is good for | Where it is dated or contested |
| --- | --- | --- |
| Ross Anderson, *Security Engineering*, 3rd ed, Wiley, 2020 | The single book I would keep if I could keep one. The chapters on deception, monitoring, forensics and usability are the frame for files 11, 13 and 14 | Enormous; some chapters are UK-policy specific |
| Jasper van Woudenberg and Colin O'Flynn, *The Hardware Hacking Handbook*, No Starch, 2021 | Physical attacks, glitching, side channels: what an attacker with the device and a bench can do, which is the honest limit of our secure boot story | Assumes a lab; that is the point |
| Bruce Dang, Alexandre Gazet and Elias Bachaalany, *Practical Reverse Engineering*, Wiley, 2014 | How someone will look at our firmware when they find it, and therefore what to leave out of it | x86 and ARM focus; the method transfers |
| Dowd, McDonald and Schuh, *The Art of Software Security Assessment*, Addison-Wesley, 2006 | Still the best checklist for reading C for the bugs that matter: lengths, integers, lifetimes | Very old, and long. Use it as a review checklist, not a course |
| Jean-Philippe Aumasson, *Serious Cryptography*, 2nd ed, No Starch, 2024 | The crypto background that makes file 05's choices reviewable by an engineer who is not a cryptographer | A book about primitives, not about protocols in the field |
| David Wong, *Real-World Cryptography*, Manning, 2021 | The engineering view: what breaks in deployment, and why parameters matter more than algorithm names | Skim the parts you already know; the deployment chapters are the value |
| Ivan Ristić, *Bulletproof TLS and PKI*, 2nd ed, Feisty Duck, 2022 | Certificate validation, pinning and the failure modes that make "the client validated the certificate" a real claim | Web-centric; the reasoning applies to any TLS client we ship |
| NIST SP 800-88 Revision 1, *Guidelines for Media Sanitization* ([CSRC](https://csrc.nist.gov/pubs/sp/800/88/r1/final)) | What "erase" can honestly mean on flash and eMMC, and why cryptographic erase is the only defensible factory reset (file 14) | Written for IT asset disposal; the crypto-erase reasoning is what we need from it |

## 16.4 Embedded C and firmware quality

| Source | What it is good for | Where it is dated or contested |
| --- | --- | --- |
| Robert Seacord, *Effective C*, No Starch, 2020 | The current, correct treatment of C's undefined behaviour and the integer and pointer rules that our static analysis depends on | Assumes a modern compiler and a willing team |
| Robert Seacord, *Secure Coding in C and C++*, 2nd ed, Addison-Wesley, 2013 | The classic catalogue of the bug classes in file 15, with the reasoning behind each | Pre-C11 in places; the classes are unchanged |
| Elecia White, *Making Embedded Systems*, 2nd ed, O'Reilly, 2024 | The best single book on the engineering discipline of firmware: budgets, state machines, testability on hardware | Not security-specific, which is why it is useful |
| **MISRA C:2012** (with amendments) | A defensible subset for code that must not surprise anyone, and a shared vocabulary for review comments | Heavy for a small team; adopt the rules that catch real bugs, document the deviations |
| **SEI CERT C Coding Standard** | The rules map one-to-one onto the failures in file 15, which makes it the better fit for a security argument than MISRA | Long; automate what you can with static analysis |
| Manès et al., *The Art, Science, and Engineering of Fuzzing: A Survey*, IEEE TSE, 2019 | The method behind "fuzz the parser in CI", including what a fuzz campaign can and cannot establish | A survey; read the parts about coverage and oracles |

## 16.5 Evidence and forensics

| Source | What it is good for | Where it is dated or contested |
| --- | --- | --- |
| **RFC 3227**, *Guidelines for Evidence Collection and Archiving* ([RFC](https://www.rfc-editor.org/rfc/rfc3227)) | **read here.** The collection discipline our custody record implements: volatile first, do not alter, record what you did | Short and old, and still the reference people cite |
| NIST SP 800-86, *Guide to Integrating Forensic Techniques into Incident Response* ([CSRC](https://csrc.nist.gov/pubs/sp/800/86/final)) | The four-phase process and the vocabulary a third party will expect | Generic IT forensics; the wireless specifics are ours to supply |
| **RFC 3161**, *Internet X.509 PKI Time-Stamp Protocol* ([RFC](https://www.rfc-editor.org/rfc/rfc3161)) | **read here.** The only standard way to bind our record to an external clock | Requires a TSA and network access; the offline fallback has to be designed, not assumed |
| Schneier and Kelsey, *Secure Audit Logs to Support Computer Forensics*, ACM TISSEC, 1999 ([paper](https://www.schneier.com/academic/archives/1999/05/secure_audit_logs_to.html)) | **read here.** Forward integrity: how to make it impossible to rewrite the past from the present | 1999 cryptography; the construction needs adapting, the threat model does not |
| Brian Carrier, *File System Forensic Analysis*, Addison-Wesley, 2005 | What a filesystem actually leaves behind, which is the reason our captures are hashed at write time and read back | FAT and NTFS focused; the principles transfer to the filesystems we ship |
| Eoghan Casey, *Digital Evidence and Computer Crime*, 3rd ed, Academic Press, 2011 | The legal framing of digital evidence across jurisdictions, and what makes a record usable in a proceeding | Jurisdiction-specific detail ages; the framing is durable |

---

## 16.6 How to use this list

Read in this order if you are implementing, not studying: the CC1101 datasheet and the 802.11 frame chapters for what the radio can do, NIST SP 800-115 Appendix B for how a test is authorised, RFC 3227 and SP 800-86 for what the evidence has to be, Anderson's monitoring and forensics chapters for why, Seacord's *Effective C* for the code, and SP 800-88 Revision 1 before anyone writes the factory reset.

Everything else on the list is a reference you pull when a specific question comes up. A reading list that nobody finishes is worse than a short one that everybody does.
