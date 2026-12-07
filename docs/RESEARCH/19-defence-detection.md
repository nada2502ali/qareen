# 19 - The defence side: rules, thresholds, and what can honestly be claimed

This is the design for the defensive detector set, written before the code so it
can be reviewed and broken first. It follows the same order as everything else
in this project: study, understand, plan, review, fix the flaws, then build.

Nothing here is measured on a radio, because there is no radio here. Every
threshold below is a starting value chosen from published behaviour and
arithmetic, and every one of them is a number the bench will have to confirm or
replace. A threshold that cannot be confirmed stays marked as unconfirmed and
the screen says so.

## 19.1 What the device actually sees

One radio, in monitor mode, hopping channels on a dwell plan. That single fact
sets the ceiling on every claim:

- Coverage is a probability, not a guarantee. A 13-channel plan at 400 ms dwell
  is a 5.2 s cycle, so a one-second burst is caught about 27 percent of the time
  and a 500 ms burst about 17 percent (file 13). Every finding carries the
  coverage line.
- Frames are lost when the hop moves, and when the callback is slow. Our own
  drops are counted and printed next to the frame count (H6).
- On a network that requires PMF, deauth and disassoc frames are protected, so
  the flood detector is blind. It says so on the screen instead of showing a
  quiet zero (H7).

## 19.2 The rules

Each rule is a claim of its own. Each has: an id, an input, a window, a
threshold, a confidence, the false positives it is known to produce, and the
bench test that would confirm it.

### R1 Deauth and disassoc flood

Input: deauth (0xC0) and disassoc (0xA0) frames, per BSSID.
Window: 10 s sliding, per BSSID.
Threshold: 5 to 19 frames in the window is WATCH; 20 or more is ALERT.
Output: the count, the window, the reason-code breakdown (counts per reason
code, top three), and the distinct source MACs if they differ from the BSSID.
Confidence: ALERT is high when the source is the BSSID itself and the reason
codes are uniform, medium when sources vary, low when the frame count is close
to the threshold and the channel dwell was poor.
False positives: a client with a broken driver reconnecting in a loop; a mesh
reconverging; a deliberate deauth from the AP's own management. All three look
identical from one radio. The screen says "flood-shaped traffic", not "attack".
Bench test: 20 deauth frames in 10 s from one BSSID, then 4 (must not alert).

### R2 Beacon flood

Input: beacons, distinct SSIDs.
Window: 60 s.
Threshold: more than 40 distinct SSIDs in the window, or more than 15 distinct
SSIDs whose transmitter is a locally administered MAC, is ALERT.
Output: distinct SSID count, distinct BSSID count, the fraction of randomised
SSIDs, and the fastest-growing prefix if there is one.
Confidence: medium at best. A conference floor, a stadium and a dense block of
flats all produce dozens of SSIDs. The randomised-MAC count is the part that
separates a flood from a crowd, and it is a heuristic.
False positives: any dense environment; privacy-randomising APs (modern phones
acting as hotspots).
Bench test: 50 beacons with distinct random SSIDs in 60 s; then 45 from a real
crowd capture (must not alert).

### R3 Probe request flood

Input: probe requests (0x40), per 10 s.
Threshold: more than 100 in 10 s is ALERT.
Output: count, distinct source MACs, the fraction of directed probes (a flood is
usually broadcast, a crowd is usually directed).
Confidence: low. Phones probe in bursts when they wake. A single phone in a bag
can produce this.
False positives: a room full of phones waking together.
Bench test: 150 broadcast probes in 10 s from one MAC; then a real capture of
normal phone behaviour.

### R4 Evil twin, three separate tests

Each is its own finding, because they have different false-positive profiles.

- R4a Same SSID on a second BSSID: SSID seen on 2 or more BSSIDs in 120 s.
  Confidence: low alone. Every campus, every mesh, every repeater does this.
- R4b Same SSID with a different security fingerprint: same SSID, different
  security tuple (open vs WPA2-PSK vs WPA3-SAE, or different RSN capabilities).
  Confidence: high. This is the shape of a downgrade attack and almost nothing
  legitimate produces it.
- R4c BSSID not in the recorded baseline for a known SSID: the SSID is in the
  baseline and this BSSID is not. Confidence: medium, and only when a baseline
  exists. With no baseline the rule reports "no baseline recorded" and says
  nothing else.

### R5 Open network where a known one used to be

Input: beacons whose SSID matches a baseline entry that was recorded as
secured, and which now advertises open or WEP.
Threshold: one frame is enough, because the observation is a fact, not a rate.
Confidence: high when the SSID matches exactly; medium on a case-insensitive
match with a different BSSID.
False positives: a legitimate network reconfigured to open; a captive portal
setup that was not there yesterday.

### R6 PMF blindness

Not a detector. A statement. When the strongest RSN selector on a network
requires PMF, the deauth detector cannot see deauth frames at all, and the
screen says exactly that rather than showing zero.

## 19.3 What a finding carries

Every finding records: rule id, the threshold and window that fired, the
observed count, the BSSIDs and SSIDs involved, the channel and dwell, the
coverage line for the window, the confidence word, the known false positives for
that rule, the firmware version, and `time_source`. The evidence record reuses
the existing chain: the finding is chained and signed like every other artifact,
and it is marked "not third-party verified" until the RFC 3161 anchor in B5
exists.

A finding is a statement about what was observed on one radio, and it says so in
its own words. It never says "attack detected".

## 19.4 Claim rows

One row per rule: C27 deauth flood, C28 beacon flood, C29 probe flood,
C30 evil twin, C31 open downgrade, C32 baseline deviation. All start UNPROVEN,
each with its named bench test. A row moves only when a real radio produced the
frames and the vectors in the tree pass. The detector app shows the state of the
rule next to the rule, so a screen can never read as a working detector on a
device that has never seen a frame.

## 19.5 Host vectors

The part that can be proven here, exactly as the RSN parser was: a frame source
that feeds synthetic frames into the rule engine, and one vector file per rule
covering: fires at threshold, does not fire one below, fires on the second
BSSID but not the first (R4a), the downgrade shape (R4b), the baseline miss with
and without a baseline (R4c), the reason-code breakdown, a window that has
expired, and a PMF network where the rule must report blindness instead of zero.

The vectors are the rule's contract. A rule without vectors is not built.

## 19.6 Critical review of this design, before building it

Flaws I can see in it now:

1. **R1's threshold is a guess.** 20 in 10 s is chosen because a real deauth
   burst is usually dozens to hundreds, but a client that reconnects on a loop
   can hit it. The window is short enough that the screen's confidence word has
   to carry the difference. Mitigation: reason-code uniformity and source
   uniformity raise confidence; neither removes the false positive.
2. **R2 and R3 are the weakest.** Both measure crowd behaviour as much as
   attack behaviour. They are included because they were promised, and their
   confidence is capped at low or medium and said on screen.
3. **R4a alone is nearly useless** and will fire on every campus. It stays
   because it is the observation R4b and R4c are built on, and because a finding
   that says "the same name is on two radios" is true and useful when the person
   reading it knows the network. It must never be shown as a single headline.
4. **The baseline is the real product.** Without it R4c and R5 are silent, and
   with it the device holds a list of where its owner has been. That is a
   privacy decision, not an engineering one: encrypted at rest with the device
   key, never transmitted, wiped by factory reset, and a rule with no baseline
   says so.
5. **Coverage is the honest limit of all of it.** A detection is a statement
   about the frames one radio happened to hear. Two detectors seeing the same
   thing at the same time is not corroboration, and the case file must not imply
   that it is.
6. **A missed detection is invisible.** Nothing in the design records what the
   device did not see, and it cannot. The coverage line is the only honest
   mitigation, and it is why the coverage line is mandatory rather than
   decorative.

## 19.7 Order of work

1. The rule engine and its input struct, in `core/`, with no LVGL and no radio:
   pure functions over frames and a clock.
2. Vectors per rule in `host/tests/test_detect.c`, run under the same make
   target as the RSN tests.
3. The claim rows C27 to C32 as UNPROVEN.
4. The screen: one section per rule, the state of the rule, the confidence, the
   false positives it is known for, and the coverage line.
5. The case file: reuse the chain, one incident per firing with its evidence.
6. The baseline: only after the owner decides how it is stored.
