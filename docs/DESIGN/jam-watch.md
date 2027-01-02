# A11 JAM WATCH: study, plan, critical review

Section 5.2, A11. Job 4 and job 5: "why did my sensors all stop at once?" The survey's shape: two independent signals on
the sub-GHz radio - a raised noise floor (RSSI on a quiet channel sitting above the learned baseline for longer than a
burst should last) and silence (a transmitter it taught going quiet past its expected interval) - with either one a
finding and both together a strong one. Working: "433.92 MHz floor up 18 dB for 6 min" or "your door sensor has missed 9
intervals". Broken: no baseline learned draws DEGRADED and the app refuses to alarm on silence. Absent: a reactive
jammer, which only transmits when it hears traffic and so looks like ordinary loss - the page says it cannot separate
that from interference. The survey's verdict line is "build after A10; it reuses the same radio path and the same
baseline store".

## What the tree has, measured on 2027-01-02 at dd308e9b

- **The sub-GHz part, and nothing that reads it.** `hb_hal_board.c:181` reads the CC1101's VERSION register and
  `hb_hal_subghz_status()` answers "CC1101 answers on SPI, no receive path yet". There is no register write, no RSSI
  read, no channel programming. This is A10's measurement and it is the same radio: `docs/DESIGN/subghz-watch.md`,
  queue item 82.
- **A rate instrument on BLE.** A9's `hb_hal_ble_watch()` hands every advertisement report to a callback and returns the
  time the radio actually scanned, and `hb_spam` counts advertisements and distinct addresses per class over a window.
  That is a real measurement of "how much traffic is in this room", which is the shape silence detection needs.
- **A stoppable dwell loop.** `hb_scanwin.h` owns the arithmetic of a scan that can be stopped between windows, with no
  radio and no RTOS in it, so a floor sweep written against it is testable on a host.
- **Window arithmetic with a precedent.** `hb_deauth.h` counts a rate over a 20 s window and a 2 s short window and
  decays severity when the burst leaves the window - the same shape as "the floor has been up for longer than a burst".
- **The radio lease.** `hb_hal_radio_acquire(..., HB_RADIO_SUBGHZ, HB_EFFECT_RADIO_RX, ...)` exists and nothing in the
  sub-GHz path takes it yet.

## What the tree does not have, measured

- **No noise-floor baseline of any kind.** `hb_baseline.h` is a store of known networks (SSID, security, BSSID) behind
  `HB_EFFECT_BASELINE_SET`, and its own header says nothing in the tree calls it, so it is a constant for the life of a
  boot. Nothing anywhere keeps a per-channel RSSI floor, a learned quiet level, or a history of one.
- **No expected-interval store.** The interval arithmetic A10 needs was written and held as a patch (queue item 82,
  `/downloads/a10-hb-burst.patch`): a fingerprint, the first sighting, the latest repeat and the interval between them.
  It is not in the tree, and it is the half of A11's silence signal that decides whether a transmitter has missed an
  interval.
- **No jam rule, and no rule for silence.** `hb_detect.h` carries `HB_RULE_TRACKER` and `HB_RULE_SURVEILLANCE`; nothing
  carries a rule for a raised floor or a missing transmitter.
- **No Wi-Fi retry or loss counter.** The ESP32's monitor path delivers frames, not the radio's own retry statistics, so
  "my Wi-Fi got worse" cannot be measured from this build - only inferred from what did and did not arrive.

## The instrument question, which decides the module

The survey puts both signals on the CC1101, and the CC1101 has no receive path in this tree. That is the whole answer to
"can A11 ship": no. A raised floor is an RSSI reading the tree cannot take, and a missed interval is a measurement of a
transmitter the tree cannot hear.

What exists is a tempting substitute, and it should be named and refused: BLE's advertisement rate could be read as
"silence" when it drops to zero. But silence in an empty room and silence under a jammer are the same reading, and a
page that alarmed on the first would fire every night in a house with nothing in it. A9's page already learned this
lesson from the other direction - it keeps a baseline so a room with eight phones does not read as an attack - and the
same baseline is what a silence detector would need before it could say anything at all.

## The effect, decided

`HB_EFFECT_RADIO_RX` and nothing else. A jammer is a transmitter; this product will not build one, and the nearest thing
it has - the offensive pages behind the gate - are not what A11 is. The page's only effect is to listen and to record a
finding.

## Plan, in the order the dependencies allow

1. **The driver, shared with A10.** `hb_hal_subghz_tune()`, `hb_hal_subghz_rx()`, `hb_hal_subghz_rssi()` and
   `hb_hal_subghz_burst()` - queue item 82, one row for one dependency. A11 adds no second row: the survey's own verdict
   says it reuses A10's path.
2. **The floor and silence arithmetic, which does not need the radio.** A `hb_floor` module: a learned quiet level per
   channel from a window of readings, a raised-floor verdict that requires the level to stay above the baseline for
   longer than a burst can last, and a missed-interval verdict that needs a learned interval and refuses to speak without
   one. Both are arithmetic on numbers the driver will hand over, so both can be proved on a host with synthetic
   readings - the same split A10 took, and the reason A10's classifier exists at all.
3. **The page, only when the driver feeds it.** Two rows - the floor with its dB and its duration, and the transmitters
   with their missed intervals - and the DEGRADED state the survey asks for when no baseline has been learned.
4. **The absent case in the page's own words:** a reactive jammer that only transmits when it hears traffic looks like
   ordinary loss, and this page cannot separate that from interference.

## Critical review

- **A raised floor has innocent causes.** A microwave, a neighbour's access point moved onto the same channel, a
  spectrum analyser on a bench. The page reports a floor and a duration, not an intent; the word "jammed" is a conclusion
  the operator draws, and the page does not draw it for them.
- **Silence needs a learned interval or it is noise.** The survey says the app refuses to alarm on silence without a
  baseline, and that refusal is the module's honesty: a DEGRADED state that says "nothing learned yet" is worth more
  than an alarm that fires on an empty room.
- **The two signals are not independent evidence of a jammer.** Both together is stronger than either, which is why the
  survey says so, but a sensor that went quiet because its battery died while the floor rose because a microwave ran is
  two innocent facts read as one guilty one. The page keeps them as two rows and never adds them into a verdict.
- **The tree cannot see a reactive jammer at all**, and the page says so rather than implying its silence detection
  covers it.
- **One dependency, one row.** A11 needs the CC1101 receive path and so does A10; filing a second queue row for the same
  driver would make the queue count a dependency twice.

## What ships, and what this document is not

Nothing ships in this commit. A11 is a study and a reference to queue item 82, because both of its signals are readings
of a radio this tree cannot read, and the one instrument that does exist (BLE's advertisement rate) measures something
that cannot tell an empty room from a jammed one.

What the study settles: the split between what waits for the driver and what does not, the refusal to ship a silence
alarm without a learned baseline, and the sentence the page must carry about reactive jammers. The floor-and-silence
arithmetic can be written and proved on this box, and it should be written with A10's burst core - both are held for the
same page-shaped reason: `check_callers` will not take a public function with no shipping caller, and the caller is a
page that cannot be drawn until the part answers.

## What the page must say it cannot see, in the page's own words

- "nothing learned yet, so this page will not alarm on silence" - the DEGRADED state the survey asks for.
- "a reactive jammer that only transmits when it hears traffic looks like ordinary loss here" - the absent case.
- "the floor is a reading, not a verdict" - the row's own limit, so a microwave is not reported as an attack.
