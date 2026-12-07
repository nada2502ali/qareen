# 18. Authorisation in Egypt: what a person can and cannot be licensed to do around security hardware

Status: research paper, primary sources only where they could be reached. Everything not verified against a primary text is marked `[unconfirmed]` with what it rests on. Nothing here is legal advice; it is what the statutes and regulators actually say, with the gaps named.

The question this answers: how could the owner get authorisation to build the capabilities the product currently refuses. The short answer is in 18.7. The rest of the paper is why.

---

## 18.1 The question is three permissions, not one

A device like Qareen needs three different permissions, held by three different mechanisms. They are routinely confused, and the confusion is where people get into trouble.

| Permission | What it covers | Who grants it in Egypt | What it does not cover |
| --- | --- | --- | --- |
| To possess or sell the hardware | the physical radio device existing in Egypt, imported, sold, used | NTRA: type approval certificate, import or manufacture permit, device licence ([Law 10/2003](https://sherloc.unodc.org/cld/uploads/res/document/egy/2003/egypt_telecommunication_regulation_act_english_html/Egypt_Telecommunications_Act_English.pdf) arts 44, 48, 52) | Transmitting on a frequency, interfering with anyone, or touching a network |
| To transmit | putting energy on a band, at a power, at a site | NTRA spectrum licence (Law 10/2003 Part 4) | Attacking a network; it authorises use of spectrum, not conduct toward a third party |
| To test someone else's system | the conduct of security testing as a service | NTRA registration certificate for cybersecurity service providers, plus individual accreditation (framework issued 1 June 2024) `[unconfirmed: framework text not retrieved, see 18.9]` | Anything outside the service list on the certificate, and nothing at all about radio interference |

A person can hold all three and still commit an offence under Law 175/2018 by attacking a network he was not authorised to touch, or by exceeding the scope he was authorised for. Permission is layered, and the criminal law sits on top of all of it.

---

## 18.2 Law 175/2018: the articles that actually bite

Primary text used: the Arabic text of Law No. 175 of 2018 as published on the Financial Regulatory Authority site, [law 175/2018 PDF](https://www.fra.gov.eg/wp-content/uploads/2025/01/%D9%82%D8%A7%D9%86%D9%88%D9%86-%D8%B1%D9%82%D9%85-175-%D9%84%D8%B3%D9%86%D8%A9-2018-%D8%A8%D8%AA%D8%A7%D8%B1%D9%8A%D8%AE-2018-08-14.pdf). Article numbers and penalty ranges below are read directly from that text. Translations are mine.

**Article 1** defines "the Authority" (الجهاز) as the National Telecom Regulatory Authority (NTRA). This matters for article 22, which is the only article that names a permission.

**Article 14** covers entering a restricted site, account or information system, deliberately, or entering by non-deliberate error and remaining without right. Penalty: imprisonment of not less than one year and a fine of 50,000 to 100,000 EGP, or either. If the entry results in destruction, erasure, change, copying or republication of the data, the penalty rises to not less than two years and 100,000 to 200,000 EGP.

**Article 15** is the one most people miss. It covers a person who *was* authorised but exceeded the limits of that right, in time or in level of access. Penalty: not less than six months and 30,000 to 50,000 EGP, or either. Authorisation is not a status, it is a boundary. A contract that is too vague to draw the boundary is worse than no contract, because it produces article 15 liability with a paper trail.

**Article 16** covers intercepting, without right, any information, data or anything transmitted over an information network or computer. Penalty: not less than one year and 50,000 to 250,000 EGP.

**Article 17** covers deliberately and without right destroying, disabling, altering, diverting or cancelling, wholly or partly, programs or stored, processed or generated data, by any means. Penalty: not less than two years and 100,000 to 500,000 EGP.

**Article 21** covers deliberately causing an information network to stop working, disrupting it, reducing its efficiency, interfering with it (التشويش عليها), obstructing it, obstructing its operation, or performing electronic processing of its data without right. Penalty: not less than six months and 100,000 to 500,000 EGP. Negligent commission: not less than three months and 50,000 to 200,000 EGP. If the offence falls on a network belonging to the State or a public legal person, or one it owns or manages: aggravated imprisonment and a fine of 500,000 to 1,000,000 EGP.

This is the article that covers radio interference with a network in Egyptian law. It is a conduct offence, not an equipment offence: no licence changes whether the conduct happened.

**Article 22** is the permission hook, and it is narrow. It criminalises possessing, acquiring, bringing in, selling, making available, manufacturing, producing, importing, exporting or circulating in any form passwords, codes, ciphers, symbols or similar data, **without an authorisation from the Authority or a justification in fact or law**, where it is established that the conduct was for the purpose of using any of them to commit or facilitate a crime under this law, or to conceal its effects or evidence, or where such use, facilitation or concealment is established. Penalty: not less than two years and 300,000 to 500,000 EGP.

Three things follow. First, the statute contemplates that NTRA may authorise this class of possession; the door exists in the text. Second, the offence has a purpose element, so the same object can be lawful or criminal depending on intent and use. Third, the authorisation it names is from NTRA, not from a client, not from a contract, and not from a university.

**Article 24** covers fabricating an email, site or private account and falsely attributing it to a natural or legal person. Penalty: not less than three months and 10,000 to 30,000 EGP; if used to harm the person it is attributed to, not less than one year and 50,000 to 200,000 EGP; if against public legal persons, imprisonment and 100,000 to 300,000 EGP.

**Article 27** covers creating, managing or using a site or private account on an information network aimed at committing or facilitating a crime punishable by law. Penalty: not less than two years and 100,000 to 300,000 EGP.

What this means for the product: deauthentication against a network the owner does not control is article 21 conduct. Capturing another party's traffic is article 16. A fake access point that impersonates a real network or person runs into article 24 and article 27. No equipment licence reaches any of these, because they are defined by conduct and by whose network it is.

---

## 18.3 Radio equipment: three separate documents, routinely mistaken for one

Primary text used: the NTRA English translation of the Telecommunication Regulation Law No. 10 of 2003, hosted by [UNODC](https://sherloc.unodc.org/cld/uploads/res/document/egy/2003/egypt_telecommunication_regulation_act_english_html/Egypt_Telecommunications_Act_English.pdf). Note the translation's own caveat: where it diverges, the Arabic prevails.

**Article 44**: it is prohibited to import, manufacture or assemble any telecommunication equipment without a licence from NTRA according to the standards and specifications it approves. The second paragraph requires NTRA to obtain consent from the Armed Forces, the National Security Authority and the Ministry of Interior before granting authorisations, for equipment specified by a resolution of the Minister of Defence.

**Article 45**: terminal equipment of types approved by NTRA, and radio and television receiving equipment, may be brought in without an NTRA licence when accompanied by a person coming from abroad for personal use. That exemption does not extend to other radio equipment except types NTRA specifies after obtaining the same consents.

**Article 48**: NTRA determines the rules and procedures for approving any type of equipment and for granting permits for importing, manufacturing, using, trading and marketing it, and sets conditions, durations and charges. It must issue or refuse within 90 days of receiving complete documents.

**Article 52**: it is prohibited to possess, install or operate any radio set within the State except after NTRA's consent and on the terms it specifies.

**Article 55** gives NTRA the right to detect unauthorised frequency use and inspect equipment. **Article 56** lets NTRA exclude types of radio equipment from licensing, with the same security consents.

Now the distinction that matters most in practice, from NTRA's own type approval FAQ of March 2024 ([PDF](https://digital.tra.gov.eg/Content/site/pages/faq/%D8%A7%D9%84%D8%A7%D8%B3%D8%A6%D9%84%D8%A9_%D8%A7%D9%84%D8%B4%D8%A7%D8%A6%D8%B9%D8%A9_%D8%B9%D9%86_%D8%A7%D8%B9%D8%AA%D9%85%D8%A7%D8%AF_%D9%86%D9%88%D8%B9_%D8%A3%D8%AC%D9%87%D8%B2%D8%A9_%D8%A7%D9%84%D8%A7%D8%AA%D8%B5%D8%A7%D9%84%D8%A7%D8%AA.pdf)):

- The type approval certificate is a certificate that the device conforms to the approved wireless, electromagnetic, electrical and health safety specifications. **It is not a permit to import or manufacture it.** Import or manufacture of shipments needs a separate import or manufacture permit from the import services department, and a licence from the device licensing department where the devices require one.
- It takes about 14 days from payment, provided the file review and sample tests pass.
- The certificate stays valid as long as the approved product does not change.
- Receive-only devices generally do need type approval (the example given is a GPS receiver), with a few exceptions such as broadcast radio and television receivers.
- Active antennas: type approval is currently optional, not mandatory.

The service description on the [NTRA digital portal](https://digital.tra.gov.eg/Landing/service/T301) describes the same thing: approval of a new telecommunications device type to confirm conformity with the wireless, electromagnetic, health and safety specifications approved in Egypt.

So: type approval answers "is this device electrically and spectrally well-behaved". It does not answer "may you transmit with it", "may you import it", "may you sell it", and it certainly does not answer "may you use it against a network". Those are three more documents plus the criminal law.

The NTRA rules for wireless device use ([regulatory rules PDF](https://digital.tra.gov.eg/content/site/pages/licenses/New_Licenses_Terms_And_Conditions.pdf)) add the operational layer: licensing terms, renewal, financial obligations, a schedule of violations and sanctions including multiples of the annual licence fee, confiscation of devices, and termination of the licence. Two clauses are worth quoting for this product: a licensee may not intercept any wireless message it is not authorised to intercept (and if intercepted unintentionally, may not disclose it except under the law or at the request of the courts or prosecution), and a licensee may not send false or misleading distress signals. The sanctions table also covers deliberate interference with other wireless services, unlicensed frequency use, lending or disposing of licensed devices without NTRA permission, and tampering with device sealing.

---

## 18.4 Cybersecurity services: Egypt does license this, since 2024

This is the part most people get wrong in the other direction, and I had it wrong before checking. Egypt has a licensing and registration regime for cybersecurity service providers. It is not a licence to own hardware, but it is the closest thing to "authorisation to do security work", and it exists.

What the secondary sources establish:

- NTRA issued the **Regulatory Framework for Providing Cybersecurity Services** on 1 June 2024, it applied with a grace period from 6 August 2024, and it was **fully in force from 7 August 2025** ([Digital Policy Alert](https://digitalpolicyalert.org/change/12355-regulatory-framework-for-providing-cybersecurity-services-in-egypt)).
- Entities providing cybersecurity services to third-party beneficiaries in Egypt must obtain a **registration certificate** from NTRA; registered companies and their authorised services and customer categories are published in a public register ([Legal 500 Egypt TMT guide, 2026](https://www.legal500.com/guides/wp-content/uploads/sites/1/2026/08/EGYPT-TMT.pdf), question 22).
- Per an Egyptian provider's detailed summary of the framework ([SOG](https://sog.eg/en/blog/ntra-cybersecurity-providers-register-egypt-buyer-checklist)): companies get a registration certificate, natural persons get **individual accreditation**; certificates run three years and are renewable; **an accredited individual may not provide services on their own and must be employed under a registered provider**; providers are split into Level-1 (may serve government, critical-infrastructure and licensed telecoms, and private sector) and Level-2 (private sector without critical infrastructure only); beneficiaries are split Category-1 and Category-2; Annex 1 service categories include penetration testing, red team, vulnerability assessment, SOC monitoring, incident response, digital forensics, integrated solutions and consulting, and training; fees for Level-1 penetration testing are quoted at 125,000 EGP issue or renewal plus a 2,000 EGP application fee, with Level-2 lower; a provider may not sell a service outside the scope on its certificate; contracting a provider that is not on the register is itself a breach of the framework by the beneficiary; self-provision for one's own use needs prior written NTRA approval plus accredited staff.
- Egyptian press reports the register growing: 45 companies accredited per one report, and later 47 accredited plus 19 provisionally accredited per the October 2026 register as summarised by SOG.

`[unconfirmed]` The framework document itself could not be retrieved from my side. The NTRA pages that host it returned 404 to both my fetcher and a browser session on 7 December 2026, and the framework PDF is not among the documents I could open. Everything in this section therefore rests on Digital Policy Alert, the Legal 500 country guide, and one Egyptian provider's summary, which agree with each other on dates, mechanism and terminology but are not the instrument. Before anyone relies on the fee figures or the Annex 1 list, open the framework PDF on the NTRA site.

What the framework does not do, as far as its descriptions go: it does not authorise radio transmission, it does not authorise possession of unapproved radio equipment, it does not authorise interference, and it does not turn a criminal act under Law 175/2018 into a lawful one. It regulates who may sell security services to whom, and it makes the buyer's contracting duty explicit. `[inferred]` from the scope of the descriptions and the absence of any radio or equipment provision in them.

---

## 18.5 So what can a person in Egypt actually be licensed to do

Honest list, with the licence named for each line.

| Activity | Route that exists | Reality |
| --- | --- | --- |
| Provide penetration testing, red team, VA, SOC, IR, forensics as a service | NTRA registration certificate for a company, plus individual accreditation for the staff who do the work | Real and operating. Needs a company; an individual cannot do it alone. Costs are published per service category `[unconfirmed: figures from secondary summary]` |
| Work as the person who does the testing | Individual accreditation, employed under a registered provider | Real. This is the realistic route for a young engineer: join an accredited firm, get accredited, learn on authorised targets |
| Own and operate radio equipment | Type approval for the model, import or manufacture permit for the shipment, device licence and spectrum licence for operation | Real, slow, and frequency-specific. Nothing about it authorises attacking a network |
| Run a test range or lab where jamming-like effects happen | A licensed spectrum allocation and NTRA consent, shielded or confined, with the security consents NTRA must obtain | Possible in principle for an institution. `[unconfirmed]` I found no published NTRA procedure for a private RF test range; it would run through the spectrum licensing process, and the Armed Forces and security consents in article 44 colour it |
| Build and sell a defensive monitoring device | Type approval plus import or manufacture permit, receive-only design avoids the transmission question entirely | The cleanest commercial route. Receive-only still needs type approval per NTRA's FAQ |
| Build and sell a device whose purpose is to attack Wi-Fi networks | None | **There is no such licence in Egypt.** See 18.7 |
| Jam, block or interfere with radio or a network | None | **There is no such licence in Egypt.** Article 21 of Law 175/2018 is a conduct offence; the NTRA sanctions table covers deliberate interference with other wireless services |
| Capture other people's credentials or traffic | None | Article 16 and article 22 of Law 175/2018. A client's consent does not reach a third party's traffic |

---

## 18.6 What a penetration-testing contract can and cannot authorise

A contract is evidence and allocation of risk between two parties. It is not a licence, and Egyptian law gives it a hard ceiling.

**What it can do**

- Establish that the target owner consented, which bears directly on the "without right" (بغير حق) element in articles 14, 16, 21 and 22. Consent from the party whose system it is, in writing, with a defined scope, is the difference between authorised testing and a criminal file.
- Define the boundary that article 15 punishes you for crossing: exact systems, exact time window, exact techniques permitted and refused, exact data handling.
- Allocate liability between the parties, require notification, set insurance, and require the provider to hold the NTRA registration the framework demands.
- Satisfy the framework's own contracting duties where the client is a Category-1 or Category-2 beneficiary: verify the provider on the register, notify the certificate level, keep the service inside the certificate scope.

**What it cannot do**

- It cannot bind anyone who is not a party. A contract with one company does not authorise anything against that company's customers, its cloud provider, its ISP, or a shared network it sits on. Egyptian Civil Code [Law 131/1948](https://portal.eta.gov.eg/sites/default/files/2024-10/law-131-1948.pdf) article 106 makes the point in the agency context: an act produces effects for the principal only where representation is established; the general rule is that obligations run between the parties who agreed them.
- It cannot validate an unlawful object or cause. Civil Code **article 135**: if the object of the obligation is contrary to public order or morals, the contract is void. **Article 136**: if the obligation has no cause, or its cause is contrary to public order or morals, the contract is void. A contract to interfere with a third party's network has an object that the criminal law forbids, so the clause is void, and the parties cannot consent their way around it.
- It cannot override the aggravated penalties. Article 21 raises the penalty where the network belongs to the State or a public legal person. A ministry cannot sign that away, and an employee of a ministry signing it does not have the capacity to.
- It cannot make unapproved radio equipment lawful, or make unlicensed spectrum use lawful. Those are Law 10/2003 questions with NTRA as the authority, not contract questions.
- It cannot protect against NTRA sanctions. The wireless device rules' sanctions run against the licensee independently of any private agreement.

**A capacity problem specific to the owner.** The Civil Code sets the age of majority at 21 full Gregorian years (article 44), and a person who has reached discretion but not majority is of diminished capacity (article 46). At 18 he can hold rights, but he cannot alone conclude the kind of binding commercial contract a pentest engagement is. `[inferred]` A guardian's involvement, or acting through a company with an adult officer, is the practical answer; the commercial-registration side of that `[unconfirmed]` and worth one question to an Egyptian lawyer.

---

## 18.7 Where the answer is "there is no such licence"

Stated plainly, because softening this is how people end up with a criminal record:

1. **There is no Egyptian licence to build, own or sell a device whose designed purpose is to attack other people's networks.** Nothing in Law 175/2018, Law 10/2003 or the NTRA frameworks creates one. Article 22 contemplates NTRA authorising possession of codes and similar data for lawful purposes, but the offence it creates is defined by purpose and use, and I found no published NTRA procedure for granting such an authorisation to a hardware developer. `[unconfirmed]` whether NTRA has ever granted one in practice.
2. **There is no licence to jam.** Not in Egypt, and not in the jurisdictions where such devices are sold openly. The United States is explicit: under 47 U.S.C. §§ 302a(b) and 333 and FCC rules it is generally illegal to operate, manufacture, market, sell, import, distribute or ship an RF jamming device, there are **no exceptions for personal, commercial, educational or vehicular use**, only certain federal agencies under strict guidelines, and advertising or selling jammers to non-federal entities is itself unlawful ([FCC, Jammer Enforcement](https://www.fcc.gov/general/jammer-enforcement)).
3. **There is no licence that makes deauthentication against someone else's network lawful.** In Egypt it is article 21 conduct. There is no permit that converts it.
4. **There is no licence to intercept.** Article 16 is absolute in form ("without right"), and the NTRA wireless rules repeat the prohibition for licensees. A pentest contract with the network owner does not authorise capturing the traffic of the people using that network, who are not parties to it.

The one thing that *is* licensable and that most people do not know about is 18.4: cybersecurity services as a business, with accredited individuals, under NTRA registration. That is a real route to doing security work with a licence behind you. It is a route to doing authorised testing as a profession, not a route to building an attack device.

---

## 18.8 How this is structured elsewhere, and the tool-versus-jammer line

**United States.** Two different legal shapes sit next to each other, and the difference is the whole lesson.

- A jammer is contraband in itself: marketing, sale, import, distribution and shipment are unlawful, with no educational exception (FCC page above). The prohibition attaches to the object and to the commercial act, not only to the harm.
- An interception device is also treated as an object, but with a defined exception: [18 U.S.C. § 2512](https://www.law.cornell.edu/uscode/text/18/2512) criminalises sending, carrying, manufacturing, assembling, possessing or selling a device knowing or having reason to know its design renders it **primarily useful for surreptitious interception** of wire, oral or electronic communications, where it has been or will be moved in interstate or foreign commerce, and advertising it. Subsection (2) exempts communication service providers and government officers and contractors acting in the normal course; subsection (3) allows advertising to providers and authorised government agencies only.
- A penetration testing tool is a lawful article whose use is regulated. The vendor's own terms carry the structure: Hak5's [Terms of Service](https://shop.hak5.org/pages/terms-of-service) state that its gear is "penetration testing tools for authorized auditing and security analysis purposes only where permitted subject local and international laws where applicable", that users are solely responsible for compliance with the laws of their locality, and that the company claims no responsibility for unauthorised or unlawful use. Its [Code of Ethics](https://shop.hak5.org/pages/code-of-ethics) puts lawful conduct and the customer's own policies at the centre, and requires that a practice not violate any law, regulation or the standards of conduct of the recipient's organisation.

The line: **a tool is sold as an instrument for authorised work, and the seller pushes the compliance duty onto the buyer; a jammer is not sold at all.** That is the commercial structure a hardware product can legally adopt, and it is also the structure that requires the product to be honest about what it does not do.

**United Kingdom.** The same two shapes.

- Interference: [Wireless Telegraphy Act 2006 s.68](https://www.legislation.gov.uk/ukpga/2006/36/section/68) makes it an offence to use apparatus for the purpose of interfering with wireless telegraphy, whether or not the apparatus is wireless telegraphy apparatus, and whether or not it is licensed. Penalty on indictment up to two years. There is no licence defence in the section.
- Access: [Computer Misuse Act 1990 s.1](https://www.legislation.gov.uk/ukpga/1990/18/section/1) requires unauthorised access with knowledge that it is unauthorised. The CPS guidance on the Act ([CPS](https://www.cps.gov.uk/prosecution-guidance/computer-misuse-act)) records *R v Bow Street Magistrates' Court and Allison* [2002] 2 AC 216: an employee authorised to access certain accounts was still guilty under s.1 for accessing data she knew she was not authorised to access, and the House of Lords made clear that the employer must clearly define the limits of the employee's authority. Authorisation is scope, not status. This is the same principle as Egyptian article 15, reached from a different direction.

**Saudi Arabia, for contrast.** The National Cybersecurity Authority runs an actual licensing service for entities providing cybersecurity services, solutions or products, with a 90-working-day service period ([NCA licensing](https://nca.gov.sa/en/services/cybersecurity-services-providers-licensing/)). Egypt's 2024 framework is the same regulatory model, newer. So "the region does not license this" is false; the region licenses *services*, and separately prohibits *interference*.

**What this means for selling a Qareen-like device abroad.** Selling a tool that does authorised testing is a normal commercial act in the US and UK, provided the tool is not primarily useful for surreptitious interception and is not a jammer, and provided the seller's terms and conduct match. Selling a jammer, or a device marketed for interference, is unlawful in both. A device that ships with deauth and jamming as headline features is closer to the second category than the first, in every jurisdiction I checked, and no marketing language fixes that.

---

## 18.9 What I could not confirm

Named so nobody builds a plan on them:

1. **The NTRA cybersecurity services framework text.** Not retrieved. The hosting pages returned 404 from both my fetcher and a browser session on 7 December 2026. Dates, the registration and accreditation mechanics, the Level and Category split, the Annex 1 service list and all fee figures come from Digital Policy Alert, the Legal 500 Egypt guide and one Egyptian provider's summary. They agree with each other; none is the instrument.
2. **Whether NTRA ever grants an authorisation of the kind article 22 of Law 175/2018 contemplates** for security tooling, and what the application would look like. No published procedure found. This is a question for NTRA directly, not for a document search.
3. **The penalty articles of Law 10/2003.** The UNODC English translation I used ends before Part 7 (Penalties); the operative prohibitions (articles 44, 48, 52) are clear, the sanction for breaching them is not verified here. NTRA's own sanctions table covers the licensing consequences (multiples of the annual fee, confiscation, termination), not the criminal penalty.
4. **The ESCC's founding decree number.** The Council's own site says Prime Minister's Decree No. 2259 of 2014 ([ESCC](https://www.escc.gov.eg/page1_1_en.html)); the Legal 500 guide says No. 1630 of 2016. One of them is wrong or they refer to different instruments. `[unconfirmed]` I did not resolve it, and nothing in this paper depends on it.
5. **Whether the framework covers hardware manufacture or sale as a cybersecurity product.** The descriptions speak of services, solutions and products; none of the summaries I read says a registration certificate permits manufacturing or importing radio hardware, and the radio regime in 18.3 would apply regardless. `[inferred]` that hardware stays under the Law 10/2003 track.
6. **A specific Egyptian radio-jamming offence** separate from article 21 of Law 175/2018 and the NTRA rules. Egyptian press and practitioner commentary describe jamming as criminal, and article 21 covers interference with a network; I did not find and verify a dedicated jamming provision. `[unconfirmed]`

---

## 18.10 What this leaves the project

The capabilities Qareen refuses are, exactly, the ones no licence in Egypt reaches: deauthentication against other people's networks, interference, credential and traffic capture, and impersonation. There is no authorisation to obtain for them, because the law defines them by conduct and by whose network it is, not by who holds what certificate.

What is available:

1. **Receive-only defensive design.** Type approval is still needed, but the transmission question disappears, and so does most of the legal exposure.
2. **Licensed hardware path.** Type approval, import or manufacture permit, device licence, spectrum licence, for defined bands and sites. Slow, document-heavy, and it authorises use of spectrum, not conduct toward a network.
3. **Services path.** Work inside an NTRA-registered cybersecurity provider as an accredited individual, or build a company that registers. This is the legitimate way to do offensive security work in Egypt, and it is a real career route for an 18-year-old who is already building the tooling.
4. **Sell the tool as a tool.** Authorised-testing framing, honest capability claims, no jammer-shaped features, and terms that put the compliance duty where the law puts it, which is on the user. That is the Hak5 structure, and it is what makes a hardware security product sellable openly.
5. **What to refuse permanently, on the record.** Jamming, deauthentication against third-party networks, credential capture, and impersonation. Not because they are hard, but because the licence the owner is asking about does not exist for them, in Egypt or in the jurisdictions where such devices are sold openly.
