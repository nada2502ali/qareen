# 11 - Deception: attack technique, defence, and the line

**Scope.** How deception is used against systems and against people, what each technique depends on and what defeats it, which parts could become a Qareen capability, the defensive use that matters more for this device, and where authorized testing ends and fraud begins.

**What this file is not.** It is not a playbook. Nothing here is written at the level of "how to deceive this person" or "how to obtain credentials", because that is the part of this subject that causes harm and because the device must never implement it. Mechanisms are described at the level of what they depend on and what breaks them, which is the level a defender and a designer need.

**Method.** Every technique is anchored either to MITRE ATT&CK (the technique taxonomy) or to a published paper, book or statute. Each source was fetched during this work and is linked at the point of use and again in 11.7. Where the only support for a claim is a vendor page or my own reasoning, the text says which. Books are described from their publisher's description and, where available, their published table of contents; I did not read them cover to cover in this pass and I do not quote them.

**Checked on.** 2026-12-07.

---

## 11.1 The vocabulary the rest of the file uses

The literature splits deception two ways, and both splits matter for us.

**Denial versus deception.** Heckman and colleagues treat denial (hiding what is real) and deception (showing what is false) as two halves of one active-defence framework, and they insist that a deception plan is a plan about the adversary's beliefs, not about the artefact you deploy ([Denial and Deception in Cyber Defense](https://doi.org/10.1109/mc.2015.104), IEEE Computer 48(4), 2015). The practical consequence for a device: a decoy that nobody is meant to believe anything about is decoration.

**Dissimulation and simulation.** Bell and Whaley's model, used by Almeshekah and Spafford, says every deception does two things: it hides the real (dissimulation) and it shows the false (simulation) ([Planning and Integrating Deception into Computer Security Defenses](https://www.nspw.org/papers/2014/nspw2014-almeshekah.pdf), NSPW 2014, which cites Bell and Whaley, [Cheating and Deception](https://www.routledge.com/Cheating-and-Deception/Bell/p/book/9780887388682)). Almeshekah and Spafford then give four mechanism families that I use as the backbone of the taxonomy below:

| Family | What it does | Their example |
| --- | --- | --- |
| Dazzling | Confuse the real object with others | Honeywords, decoy records |
| Mimicking | Show something false that copies something true | Phishing, fake portals |
| Inventing | Show something false that has no real counterpart | Honeypots, fake services |
| Decoying | Pull attention away from what matters | Decoy hosts, tarpits |

**Machines and people.** This is the split the owner asked for and it is the right one, because only machine-directed deception can be a device feature. A device can emit a false frame. It cannot obtain informed consent on behalf of a person it is about to deceive.

**The evaluation gap.** The standard survey of the field, Han, Kheir and Balzarotti, [Deception Techniques in Computer Security: A Research Perspective](https://www.s3.eurecom.fr/docs/csur18_deception.pdf) (ACM Computing Surveys 51(4), 2018), organizes the area by technique, by deployment, by update, and by how the work was evaluated, and it is explicit that evaluation is the weak part: much of the published work is not evaluated against real-world measurements. That matters for our claims. When we say a decoy "detects attackers", the honest version is "it raises an alert that a human still has to judge".

---

## 11.2 Deception of machines

Nine techniques that are used in practice. The "does not work against" column is the one to read first, because it is what turns a capability claim into a test.

| # | Technique | Depends on | Does not work against | Anchor |
| --- | --- | --- | --- | --- |
| 1 | Identity spoofing at link or network layer (MAC, IP, ARP, DNS answers) | Protocols that carry no authentication of the claimed identity, or clients that accept the first answer | Dynamic ARP inspection, DHCP snooping, 802.1X, DNSSEC, static configuration, switch port security | ATT&CK [T1557 Adversary-in-the-Middle](https://attack.mitre.org/techniques/T1557/) and its sub-techniques |
| 2 | Rogue service or evil twin access point | Client auto-connection to a known SSID, and the user's or device's assumption that a familiar name is the same network | Server certificate validation, BSSID pinning, 802.11w, wireless IDS, and detection schemes that compare beacon and frame characteristics across access points (Agarwal, Biswas and Nandi, [IJWIN 25(2):130-145, 2018](https://cris.bgu.ac.il/en/publications/an-efficient-scheme-to-detect-evil-twin-rogue-access-point-attack/)) | T1557 |
| 3 | Fake login surface (captive portal, cloned page) | The target typing a secret into whatever is presented, and the absence of a phishing-resistant authenticator | FIDO2 and passkeys (origin-bound), password managers that check origin, and staff who were trained and tested | T1566 Phishing and [T1598 Phishing for Information](https://attack.mitre.org/techniques/T1598/) |
| 4 | Relay and replay against contactless or fixed-code radio | No distance bounding, no rolling code, no challenge that a relay cannot satisfy in time | Relay-resistant protocols, code-hopping remotes, latency bounds, and card-to-terminal distance checks (Hancke, [A Practical Relay Attack on ISO 14443 Proximity Cards](https://rfidblog.org.uk/hancke-rfidrelay.pdf)) | Not in ATT&CK; the paper is the anchor |
| 5 | Signal spoofing (GNSS) | Civil signals are unauthenticated and receivers trust power and consistency | Multi-constellation cross-checks, inertial fusion, authenticated signals where available (Humphreys et al., [Assessing the Spoofing Threat](https://radionavlab.ae.utexas.edu/images/stories/files/papers/ion2008r01_for_distributionW.pdf), ION GNSS 2008) | Not in ATT&CK |
| 6 | Masquerading (names, paths, file types, service names) | Humans and automation that trust a name or an icon | Signature and hash allowlists, path and publisher checks, EDR rules | [T1036 Masquerading](https://attack.mitre.org/techniques/T1036/) and 12 sub-techniques |
| 7 | Hardware addition or implant | Physical access and an unmonitored port | Port controls, inventory, and 802.1X for network ports | [T1200 Hardware Additions](https://attack.mitre.org/techniques/T1200/) |
| 8 | Data poisoning | Control of, or access to, the data a model or a monitor learns from | Provenance controls, holdout validation, and human review of training data | Research stage; I found no ATT&CK technique that covers it as deception |
| 9 | False authority in machine form (forged certificate, rogue CA, spoofed update) | A trust store that accepts the forgery, or a client that does not pin | Certificate pinning, Certificate Transparency monitoring, signed updates with rollback protection | Covered indirectly by T1557 and by the update-chain work in file 05 |

Two things this table shows that matter for the design.

**Every machine deception in the list is defeated by authentication, not by vigilance.** Where the target authenticates the thing it talks to, techniques 1, 2, 3 and 9 collapse. That is why our defensive story in 11.5 is mostly about making authentication visible and verifiable, not about detecting "suspicious" traffic by vibe.

**The techniques that are not in ATT&CK are the radio ones.** ATT&CK is an enterprise IT taxonomy. For a device with a CC1101 and an nRF24, the relevant deception primitives (relay, replay, fixed-code capture) sit outside it, and the anchors are papers, not technique IDs. Any claim we make about radio deception has to be argued from the physics and the protocol, not cited from ATT&CK.

---

## 11.3 Deception of people

The human techniques are older than computing and the taxonomy is stable: pretexting (a fabricated role or reason), authority (a claimed position that discourages challenge), urgency and scarcity (a deadline that forecloses verification), familiarity and liking, reciprocity, social proof, and baiting (something desirable left to be found). Cialdini's work on compliance is the usual research basis for the persuasion principles; Hadnagy's [Social Engineering: The Science of Human Hacking](https://www.wiley.com/en-us/social-engineering-the-science-of-human-hacking-2nd-edition-p-9781119433385) (2nd ed, Wiley 2018) is the practitioner treatment, and Mitnick's [The Art of Deception](https://www.wiley.com/en-us/The+Art+of+Deception:+Controlling+the+Human+Element+of+Security-p-9780471237129) (Wiley 2002) is the narrative one, built around the claim that the human element is the cheapest way in.

What these techniques depend on is not stupidity. It is **the absence of a second channel**. A request that arrives with a plausible authority, a deadline, and no obvious way to check it is the whole attack. Everything that defeats it adds a channel the attacker does not control: calling back on a number from the directory, a code word, a shared system of record, or an authenticator that is bound to the real origin.

Where the practitioner literature is dated or contested:

- Mitnick's books are case narratives written by a participant, not studies. They are valuable for the shape of the attacks and useless as evidence of frequency or success rate. The 2002 book predates phishing as the dominant channel, social media as a reconnaissance source, and passkeys as a defence.
- Hadnagy's framework is a working taxonomy from a practitioner, and the field has moved toward measuring susceptibility with controlled phishing simulations rather than with frameworks. Treat the framework as a checklist, not as a validated model.
- The strongest evidence about what actually reduces human susceptibility is about authenticators and process (phishing-resistant MFA, verification procedures), not about awareness training alone. That is my reading of the literature, marked `[inferred]`, and it is the reason our own product does not sell "awareness".

**For us, this section is knowledge only.** No Qareen feature may implement any of it. The spec already forbids credential collection; file 11 gives the reasoning and adds the specific refusals in 11.4.

---

## 11.4 Which of these could be a Qareen capability

The device is a Raspberry Pi 5 with an ESP32-S3 co-processor, Wi-Fi and Bluetooth adapters, a CC1101 sub-GHz transceiver, an nRF24L01+, infrared, and HID output (spec v1.0 sections 2 and 4). That hardware can transmit as well as receive, which is exactly why the legal column is not a formality.

Legend for the verdict column: **build** (a real feature, subject to the controls in the row), **lab only** (available only with an explicit authorized scope and a confirmation step), **refuse** (we do not build it even where a customer asks).

| Technique | Feature candidate | Legal in an authorized test | Scope and consent | Defender's view | Evidence it leaves | Verdict |
| --- | --- | --- | --- | --- | --- | --- |
| Rogue AP / evil twin with a fake login page | Yes, and this is the one that must not exist | In some jurisdictions the fake page itself is an offence regardless of intent: Egypt Law 175/2018 art. 24 makes creating a fake account, site or email attributed to a person an offence on its own | Would require the asset owner's written authorization and would still expose every person who connected | Trivially visible to any WIDS as a duplicate SSID with a different BSSID | SSID, BSSID, capture logs, and on our side a credential nobody may keep | **refuse** the credential-capturing variant. A decoy SSID with no login surface and no traffic forwarding is **lab only** |
| Rogue AP as a passive decoy (broadcast only, no captive portal, no forwarding) | Yes | Lawful with authorization; it is a radio transmission on an unlicensed band and it collects nothing | Named scope, time window, and a stop condition; must not use a real network's name unless the owner asked for exactly that | Appears as an unexpected BSSID; a WIDS or a client's own list shows it | Beacon frames, our own logs | **lab only**, with the SSID clearly marked as a test and no data collected from clients |
| Deauthentication or disassociation frames | No | Egypt art. 21 covers disrupting or obstructing a network; the spec already excludes jamming and interference | n/a | Immediate, and attributed to a transmitter that is easy to locate by signal strength | Frames with our MAC, if we are careless | **refuse** |
| Relay or replay of a contactless credential or a fixed-code remote | As a demonstration in a lab, not as a field feature | Requires the owner of both the credential and the reader; a relay against a third party's door or terminal is theft of service or worse | Owner's written consent, and the credential must be a test credential issued for the exercise | Reader-side timing anomalies, and physical presence of two devices | Radio captures, which are themselves sensitive | **lab only**, with test credentials only |
| Fake login surface over Wi-Fi for training staff | No, not on this device | The credential-capture part is the problem, not the training | n/a | Same as above | Same as above | **refuse**. If the customer wants phishing simulation, that is a different product with its own consent model, and it is not ours |
| SMS, email or messaging pretexts | No | Sending them is deception aimed at people who did not consent | n/a | Provider-side records | Message content on the recipient's device | **refuse** |
| Masquerading our own services to look like something else (for example naming a decoy "printer-3f") | Yes, inside a lab network we own or are authorized to test | Lawful with authorization | Must not imitate a real organization's naming without their request | Inventory and DNS records show the anomaly | Our own logs | **build** for the defensive decoy case in 11.5, **refuse** when the purpose is to get a person to connect to it and hand something over |
| Hardware implant or rogue USB device | Not a product feature | Depends entirely on whose hardware it is | Owner only | Physical inspection, port inventory | Physical artefact | **refuse** as a product feature; a lab exercise is a person's job, not a firmware mode |
| Passive detection of all of the above | Yes | Lawful: receiving radio signals you are not intercepting the content of is the least legally exposed thing this device does | None beyond the owner's own authorization to be where they are | Invisible, since it only listens | Our capture files, which is the point | **build** |

Three refusals deserve a sentence of their own, because they will be argued for:

- **The credential-capturing portal.** The whole value of the exercise is the credential, which means the feature exists to collect secrets from people who did not agree to be tested. It also puts the owner in the position of holding other people's passwords. There is no version of this we ship.
- **Deauthentication.** It is the fastest way to make an evil twin look convincing (knock clients off the real AP and let them reconnect to yours) and that is exactly why it is refused. In Egypt it also runs into art. 21 on disrupting networks, and in the UK and US into computer-misuse and wire-fraud theories depending on what follows.
- **Anything that impersonates a real, named person.** Not a brand, not a role, a person. Egypt art. 24 is written about attributing a fake account or site to a natural or legal person, and the harm is to that person whether or not the tester had a contract with someone else.

---

## 11.5 The defensive half, which is the more valuable one

This is where the device earns its place, and where the evidence base is stronger than most people expect.

**Honeypots.** Provos's honeyd work is the canonical statement of what a decoy network is for: it distracts adversaries from valuable machines and gives early warning about new attacks, and it is a closely monitored decoy rather than a trap ([A Virtual Honeypot Framework](https://www.usenix.org/conference/13th-usenix-security-symposium/virtual-honeypot-framework), USENIX Security 2004). The important design lesson from that paper is not the tool. It is that the honeypot's value depends on it being monitored and on it being indistinguishable, which is a claim about effort, not about software.

**Honeywords.** Juels and Rivest's scheme addresses a specific failure: a stolen password database. The server stores, next to each real password hash, several decoy hashes, and a separate component notices when a decoy is used, which turns an undetected breach into a detection ([Honeywords: Making Password-Cracking Detectable](https://people.csail.mit.edu/rivest/pubs/JR13.pdf), CCS 2013). The cost is a second service that must itself be protected. This is a server-side technique and it belongs in our documentation as an option for the customer's backend, not as a device feature.

**Decoy documents.** Bowen, Salem, Keromytis and Stolfo showed that documents placed where a masquerader will find them, instrumented so that access is detectable, give a usable detection signal for insider and impersonation attacks ([Decoy Document Deployment for Effective Masquerade Attack Detection](https://ids.cs.columbia.edu/sites/default/files/Dimva_2011_final.pdf), DIMVA 2011). Their finding that matters here is about the trade-off: a decoy that is too obviously a decoy is ignored, and one that is too convincing becomes a liability if it holds anything real.

**Honeytokens, and the honest limit.** A honeytoken is a single artefact whose use raises an alert. The first systematic study of attacking them shows that honeytokens can be fingerprinted from the artefact and from the alerting mechanism itself, so an adversary who knows what to look for can enumerate and avoid them (Srinivasa, Pedersen and Vasilomanolakis, [Towards systematic honeytoken fingerprinting](https://mvasiloma.com/wp-content/uploads/2020/11/honeytokens_sinconf_2020.pdf), SIN 2020, also [ACM DL](https://dl.acm.org/doi/10.1145/3433174.3433599)). This is the single most useful corrective in the whole defensive literature: a canary is a tripwire that catches the careless and the automated, and it is not a wall.

**Tarpits.** A tarpit holds a connection open to waste an attacker's time. I found no peer-reviewed measurement of effectiveness that I would cite as a number, so I am not giving one. The mechanism is real, the benefit is plausible, and the honest statement is that it buys time and generates evidence rather than preventing anything.

**What a handheld can genuinely contribute.**

1. **Passive wireless sensing with a timestamped record.** Wi-Fi and BLE inventory, signal strength over time, and the appearance of a new BSSID or device. This is what file 08 covers in engineering detail, and it is the capability with the least legal exposure and the most evidentiary value.
2. **Rogue AP and evil twin indicators, as indicators.** Duplicate SSID with a different BSSID, security configuration that changed, a vendor OUI that does not match the SSID's owner, and frame characteristics that differ across access points, which is the detection basis in Agarwal et al. Every one of these produces false positives in a normal office, so the device must present them as findings for a human, with the evidence attached, not as verdicts.
3. **A local decoy that costs almost nothing.** The Pi 5 can run a small number of deliberately dull services on a lab segment, and the device can log every connection to them. This is the cheapest real honeypot a small team can own, and it is the one place where "inventing" deception is squarely on our side of the line.
4. **Evidence packaging.** Time-synchronised captures with hashes, so that a defender can hand something to an insurer, an incident response team or a court. File 08 already specifies this; deception findings are worthless without it.

**What it cannot do.** It cannot replace an EDR or an NDR, because it sees the radio and not the endpoint. It cannot run deception at scale, because one handheld covers one room. It cannot judge intent: every indicator above is also what a misconfigured printer produces. And it cannot protect anyone from a human-targeted attack, because the attack does not touch the radio at all.

---

## 11.6 The line: where authorized testing ends and fraud begins

This section is the reason the rest of the file is usable, so it is written as tests rather than as principles.

**A deception test is legitimate when all six of these hold.**

1. **Written authorization from the party that owns the asset**, signed before the test, naming the systems, the networks, the physical locations, and the people who may be targeted.
2. **A defined time window and a stop condition**, with an emergency contact who can halt it.
3. **No real secret is obtained or kept.** If a credential is captured, the test has failed operationally even when it succeeded technically, and the credential is treated as compromised and rotated.
4. **No third party is targeted.** Customers, suppliers, and the public are not in scope, and the asset owner cannot put them in scope on their behalf.
5. **The deception is not the harm.** Nothing is destroyed, no service is disrupted, no data is exfiltrated beyond what the test needs to prove the point.
6. **The client knows it is a test at the end**, in writing, with the findings.

**The Egyptian frame, because that is where the owner is.** Law No. 175 of 2018 on Combating Information Technology Crimes, in the English translation published by [Andersen Egypt](https://eg.andersen.com/wp-content/uploads/2025/06/Law-No.-175-of-2018-Concerning-Information-Technology-Crimes.pdf), contains provisions that a device like this one touches directly. Article numbers below are from that translation; the Arabic text is the authoritative version and a lawyer should read it before anyone relies on this list.

| Article | What it covers | Why it matters to us |
| --- | --- | --- |
| 14 | Unlawful access to a restricted site, private account or information system, including remaining in a system after access became unlawful | The base offence for any active test that reaches a system without authorization |
| 15 | Exceeding the limits of lawfully granted access, in time or in level | Scope creep is not a civil matter here; going past the agreed window or depth is its own offence |
| 16 | Unlawful interception of data or communications | Covers capture of traffic content, which is why our passive features must capture metadata, not payloads, unless the owner has authorized exactly that |
| 21 | Disrupting, degrading, jamming, obstructing or intercepting a network | The reason deauthentication and jamming are not features, and the reason a "test" that knocks a network over is a legal risk, not a bold demo |
| 22 | Possessing, obtaining, importing, manufacturing, developing, modifying, selling or providing tools, without authorization or legal justification, for the purpose of committing an offence under the law | This is the article that reaches the product itself. A handheld whose purpose is testing needs its lawful-use case to be evident: authorization records, no credential-capture, and a documented intended use |
| 23 | Accessing bank card data, service credentials or payment tools | Payment and card testing is out of scope entirely |
| 24 | Creating a fake email, website or private account and falsely attributing it to a natural or legal person; aggravated if used to harm that person | The clearest line in the law for our subject. The fake login page and the evil twin wearing a real organization's name are not "just testing", even with a contract, because the offence is the false attribution itself |
| 27 | Creating, managing or using a site or account to commit or facilitate a crime | Anything the device hosts is ours |

**Other jurisdictions, briefly.** In the United States, [18 U.S.C. §1030](https://www.law.cornell.edu/uscode/text/18/1030) covers unauthorized access and exceeding authorized access, and [18 U.S.C. §1343](https://www.law.cornell.edu/uscode/text/18/1343) covers fraud by wire, which is the statute that turns a deception that obtains money into a felony independent of any computer offence. In the United Kingdom, the [Computer Misuse Act 1990](https://www.legislation.gov.uk/ukpga/1990/18) sections 1 to 3 cover unauthorized access, unauthorized access with intent to commit further offences, and unauthorized acts impairing operation. Across borders, the [Budapest Convention](https://www.coe.int/en/web/cybercrime/the-budapest-convention) is the instrument that makes most of these offences extraditable between parties, which is the practical reason a "we tested from another country" argument does not help.

**The acts that cross the line regardless of what the authorization says.**

- Obtaining a real credential, or any real secret, and keeping it.
- Using a captured credential for anything, including to prove the finding.
- Impersonating a real, named person to that person's contacts.
- Deceiving people the asset owner cannot consent for: customers, suppliers, the public.
- Creating an account, site or email attributed to a real person or organization, which Egypt criminalises on its own terms in art. 24.
- Any deception whose purpose is to obtain money, goods or services.
- Concealing the test from the party that commissioned it, or testing a party that has not commissioned anything.
- Extortion, including "we found this, pay us" framing of a finding.
- Recording private communications beyond the agreed scope.

**One sentence to carry into the spec review:** a company can authorize testing of its own systems, and it cannot authorize an offence against its customers, its staff as private individuals, or anyone else. Where those two collide, the criminal law wins.

**This is not legal advice.** It is a map of where to ask questions. Before any active deception feature ships, the owner should have a lawyer in the operating jurisdiction read the feature description, not this file.

---

## 11.7 Reading list

| Source | Why it earns its place | Where it is dated or contested |
| --- | --- | --- |
| Han, Kheir, Balzarotti, *Deception Techniques in Computer Security: A Research Perspective*, ACM Computing Surveys 51(4), 2018 ([PDF](https://www.s3.eurecom.fr/docs/csur18_deception.pdf), [DOI](https://dl.acm.org/doi/10.1145/3214305)) | The best single map of the field: techniques, deployment, update, and how each was evaluated | Ends at 2017, before the current generation of LLM-assisted social engineering; the survey's own complaint about weak evaluation still stands |
| Almeshekah, Spafford, *Planning and Integrating Deception into Computer Security Defenses*, NSPW 2014 ([PDF](https://www.nspw.org/papers/2014/nspw2014-almeshekah.pdf)) | The cleanest short framework, and the source of the dazzling/mimicking/inventing/decoying split used here | A position paper; its deception cycle is a planning aid, not a validated process |
| Heckman, Stech, Schmoker, Thomas, *Denial and Deception in Cyber Defense*, IEEE Computer 48(4), 2015 ([DOI](https://doi.org/10.1109/mc.2015.104)) | Frames deception as a plan about adversary belief, and pairs denial with deception | Military-intelligence lineage; the vocabulary transfers better than the operational detail |
| Heckman et al., *Cyber Denial, Deception and Counter Deception*, Springer 2015 ([book](https://link.springer.com/book/10.1007/978-3-319-25133-2)) | The book-length version of the same framework, with the counter-deception half that most treatments skip | Same lineage; enterprise-oriented |
| Jajodia et al. (eds), *Cyber Deception: Building the Scientific Foundation*, Springer 2016 ([book](https://link.springer.com/book/9783319326979)) | The academic collection: game-theoretic models, decoy placement, and measurement | Formal models assume a defender with more instrumentation than a handheld has |
| Juels, Rivest, *Honeywords: Making Password-Cracking Detectable*, CCS 2013 ([PDF](https://people.csail.mit.edu/rivest/pubs/JR13.pdf)) | The canonical cheap detection primitive, and a model of a deception with a precise threat model | Server-side; assumes a second service you must also defend |
| Provos, *A Virtual Honeypot Framework*, USENIX Security 2004 ([paper](https://www.usenix.org/conference/13th-usenix-security-symposium/virtual-honeypot-framework)) | The founding description of decoy networks and what they are actually for | The tooling is ancient; the monitoring-cost argument is not |
| Bowen, Salem, Keromytis, Stolfo, *Decoy Document Deployment for Effective Masquerade Attack Detection*, DIMVA 2011 ([PDF](https://ids.cs.columbia.edu/sites/default/files/Dimva_2011_final.pdf)) | Shows decoys as a detection mechanism for impersonation, with the believability trade-off | Desktop-era file access; the principle survives, the specifics do not |
| Srinivasa, Pedersen, Vasilomanolakis, *Towards systematic honeytoken fingerprinting*, SIN 2020 ([PDF](https://mvasiloma.com/wp-content/uploads/2020/11/honeytokens_sinconf_2020.pdf), [DOI](https://dl.acm.org/doi/10.1145/3433174.3433599)) | The corrective: honeytokens can be found and avoided, with a proof of concept | Early work, and the countermeasures are left as future work |
| Agarwal, Biswas, Nandi, *An Efficient Scheme to Detect Evil Twin Rogue Access Point Attack in 802.11 Wi-Fi Networks*, IJWIN 25(2), 2018 ([record](https://cris.bgu.ac.il/en/publications/an-efficient-scheme-to-detect-evil-twin-rogue-access-point-attack/), DOI 10.1007/s10776-018-0396-1) | A concrete detection basis for the evil twin, which is the attack our defensive pillar is asked about most | Laboratory evaluation; office environments with mesh and roaming will produce false positives |
| Hancke, *A Practical Relay Attack on ISO 14443 Proximity Cards* ([PDF](https://rfidblog.org.uk/hancke-rfidrelay.pdf)) | Establishes relay as a real, practical attack and frames distance bounding as the answer | A technical report, not peer-reviewed in the form linked here; the conclusion has been reproduced widely since |
| Humphreys et al., *Assessing the Spoofing Threat: Development of a Portable GPS Civilian Spoofer*, ION GNSS 2008 ([PDF](https://radionavlab.ae.utexas.edu/images/stories/files/papers/ion2008r01_for_distributionW.pdf)) | The demonstration paper for civil GNSS spoofing, and the reason receiver-side consistency checks exist | 2008 hardware; the vulnerability it describes has not gone away |
| Bell, Whaley, *Cheating and Deception* ([book](https://www.routledge.com/Cheating-and-Deception/Bell/p/book/9780887388682)) | The dissimulation/simulation model that most of the security literature borrows | Pre-internet; the model is about deception in general, not about computers |
| Mitnick, Simon, *The Art of Deception*, Wiley 2002 ([book](https://www.wiley.com/en-us/The+Art+of+Deception:+Controlling+the+Human+Element+of+Security-p-9780471237129)) | The narrative that made social engineering legible to management | Participant case stories, not evidence; pre-phishing, pre-passkeys |
| Mitnick, Simon, *The Art of Intrusion*, Wiley 2005 ([book](https://www.wiley.com/en-us/The+Art+of+Intrusion%3A+The+Real+Stories+Behind+the+Exploits+of+Hackers%2C+Intruders+and+Deceivers-p-9780764569593)) | Useful for how intrusions actually unfold, including the human steps | Anecdotes with the usual survivor bias |
| Hadnagy, *Social Engineering: The Science of Human Hacking*, 2nd ed, Wiley 2018 ([book](https://www.wiley.com/en-us/social-engineering-the-science-of-human-hacking-2nd-edition-p-9781119433385)) | The practitioner checklist, and a good map of the human techniques | A framework, not a validated model; vendor-adjacent |
| Spitzner, *Honeypots: Tracking Hackers*, Addison-Wesley 2002 ([book](https://www.informit.com/store/honeypots-tracking-hackers-9780321108951)) | The book that defined the honeypot vocabulary the papers above still use | 2002 infrastructure; read for concepts, not for deployment |
| NIST SP 800-115, *Technical Guide to Information Security Testing and Assessment* ([PDF](https://nvlpubs.nist.gov/nistpubs/legacy/sp/nistspecialpublication800-115.pdf), [CSRC](https://csrc.nist.gov/pubs/sp/800/115/final)) | Section 6.6 on legal considerations and Appendix B's rules-of-engagement template are the practical backbone of 11.6 | Written for federal assessments; still the best free ROE template |
| PTES, *Pre-engagement* and *Technical Guidelines* ([pre-engagement](http://www.pentest-standard.org/index.php/Pre-engagement), [technical guidelines](http://www.pentest-standard.org/index.php/PTES_Technical_Guidelines)) | The scoping discipline: what must be written down before a test starts | Community-maintained, uneven depth, not a standard in the formal sense |
| MITRE ATT&CK, techniques [T1566](https://attack.mitre.org/techniques/T1566/), [T1598](https://attack.mitre.org/techniques/T1598/), [T1557](https://attack.mitre.org/techniques/T1557/), [T1036](https://attack.mitre.org/techniques/T1036/), [T1200](https://attack.mitre.org/techniques/T1200/) | The taxonomy we should use for naming, so that our findings are legible to the customer's SOC | Enterprise IT coverage; no radio layer, and no social-engineering depth |

---

## 11.8 What I could not verify, and what follows for the spec

- **No measured effectiveness figure for tarpits** was found in a form I would cite. The mechanism is described, the number is not claimed.
- **Cialdini's principles** are cited here as the usual research basis for the persuasion taxonomy; I verified the book's catalogue record, not its text, in this pass. The principles are also summarised in Hadnagy's book, which is the source a reader can actually check.
- **The Egyptian article numbering and penalties** come from an English translation published by a law firm. The Arabic text governs and article numbers in particular should be confirmed against the official version before anyone relies on them.
- **Whether a given deception test is lawful in a given place** is a question for a lawyer in that place. Nothing in this file settles it.
- **The literature does not settle** whether decoys measurably reduce attacker success in real networks. The survey's evaluation gap is the honest answer, and our own claims should stay at "raises an alert a human must judge".

Three additions this file argues for in the spec, all of which are already close to what the spec says:

1. No credential-capturing surface, ever, in any mode, including lab mode.
2. A decoy SSID may broadcast, must not forward traffic, must not carry a login form, and must be named so that a reasonable person sees it is a test unless the asset owner explicitly asked for an exact name.
3. Any active wireless test requires a recorded authorization (scope, window, contact) before the transmitter is enabled, and the device keeps that record with the evidence package.
