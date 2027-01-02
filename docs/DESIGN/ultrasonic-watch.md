# A12 ULTRASONIC WATCH: study, plan, critical review

Section 5.2, A12. Job 1 and job 4: "is this room or this app sending sounds I cannot hear?" The survey's shape: modulated
carriers in the 17-22 kHz band, which is where commercial ultrasonic tracking beacons live; a spectrum of the inaudible
band, tonal carriers flagged, simple modulation patterns named, and the times they appeared logged. Working: "carrier at
19.2 kHz, on for 40 s, off for 20 s" with a level trace. Broken: if the capsule's response above 18 kHz is too weak the
app says "microphone rolls off above 17.5 kHz; nothing above this line is measurable" and marks the band unverified - and
the survey is explicit that this has to be measured on a real board before the app is claimed. Absent: beacons below the
noise floor, and any acoustic channel outside the microphone's range. The survey's verdict line is "prototype now, ship
only after the mic response is measured".

## What the tree has, measured on 2027-01-02 at cde6aa56

- **Boards that carry a microphone, in the vendor's documentation.** The T-Embed CC1101's manifest `doc` field names
  "BOARD_MIC_CLK 39" from the vendor's `utilities.h` and records that `sd_cs` had been pinned at 39, which is the
  digital microphone's clock. So the hardware this product would use exists on at least one board the tree knows.
- **A sensor inventory page.** `app_sensors.c` walks the I2C bus and draws what answered. It is the tree's only page
  about a sensor, and it reads I2C only.
- **The radio lease and the effect types.** `hb_hal_radio_acquire(..., HB_EFFECT_RADIO_RX, ...)` and the finding record
  (`hb_findings_add`) are the shapes a detector uses; A7, A8 and A9 all use them.

## What the tree does not have, measured

- **No I2S anywhere.** Searching `components/qareen` for `i2s`, `I2S`, `pdm` and `PDM` returns one unrelated comment in
  `app_sensors.c`. There is no capture path, no channel configuration, no ring buffer of samples.
- **No microphone pin in any manifest.** None of the six board manifests carries a field for a microphone clock, data
  line, or power enable: measured by reading every manifest's keys for `mic`, `i2s` and `audio`, all empty. The vendor
  documentation names the pin and the schema cannot hold it, so the board profile would have to grow a field before an
  app could ask for the part.
- **No DSP.** No `esp-dsp` dependency in the component's CMakeLists, no `dsps_` symbol, and no FFT of any kind in the
  tree. `sdkconfig.defaults` sets no DSP option.
- **No microphone response measurement, and no board to make one on.** The survey's own broken case depends on knowing
  where the capsule rolls off, and this machine has no board attached: the same absence that has held Q888, Q889 and
  Q890 open.

## The instrument question, which decides the module

The survey's "prototype now" rests on the microphone existing and being capturable. Measured against this tree, three of
the four pieces are missing: the pin is documented but not in the schema, the capture path does not exist, and the FFT
does not exist. The fourth piece - the capsule's response above 18 kHz - cannot be measured here at all, and the survey
says the app must not be claimed until it is.

So the honest split is narrower than A10's or A11's. There is a piece that can be built and proved on this box: the
detector's arithmetic. Given a spectrum - an array of magnitudes per bin and the bin width - a tonal carrier is a peak
that stands above its neighbours by a margin and holds its frequency; a simple modulation is that peak switching on and
off with a period; and a beacon's log is those events with times. That is arithmetic on numbers, exactly like A10's
classifier, and it can be tested with synthetic spectra whose answers are known.

What cannot be built here is everything that produces the spectrum, and the band-coverage sentence that depends on the
capsule. A page that drew a spectrum from a capture path that does not exist would be the empty-frame failure again, and
a page that claimed the band above 17.5 kHz without measuring the capsule would be claiming the one fact the survey
insists must be measured.

## The effect, decided

`HB_EFFECT_ACOUSTIC_RX`, a new member of the effect list with its own words, decided by the owner on 2027-01-02. The
alternative - drawing `HB_EFFECT_RADIO_RX` on a microphone page - is the defect this project keeps closing: the record
naming an act nobody chose. A reader of the chain will see an acoustic receive and not a radio one, which is what
happened.

## The privacy promise, decided and enforced

Decided by the owner on 2027-01-02, and it is a constraint on the code before it is a sentence on the page: the capture
is bounded to the analysis window, nothing is written to storage, and the page says so in its own voice. The order is
deliberate - the code is made true first, and then a gate fails the build if the capture ever starts keeping the window
or a write of sample data appears in the path. A promise drawn on a page and enforced nowhere is the sentence-in-the-tree
defect with a person's privacy behind it.

## Plan, in the order the dependencies allow

1. **The schema, and it is the first blocker.** A microphone in the board profile: clock pin, data pin, power enable, and
   the direction the part needs. Six manifests, one field set, and the board-docs gate reading it.
2. **The capture path.** An I2S/PDM receive driver in `interfaces/`, delivering a bounded block of samples with the
   sample rate and the block's time, leased like every other radio and never transmitting.
3. **The FFT.** `esp-dsp` as a dependency, or a small real FFT in core. Which one is a decision with a cost: the
   dependency is a library the smallest board must carry, and a hand-written FFT is code this project would own.
4. **The detector's arithmetic, which does not wait for any of the above.** A `hb_tone` module: a spectrum in, tonal
   carriers out with their frequency and level, a modulation guess from the peak's on/off pattern, and a log of the times
   they appeared. Testable with synthetic spectra - a single bin raised, a pair of bins alternating, a flat floor.
5. **The band-coverage measurement.** On a board, with a known source: where the capsule rolls off. Until that is done the
   page carries "microphone response not measured on this board; the band above 17.5 kHz is unverified" and marks the
   band unverified, which is the survey's own broken case.
6. **The page, last.** The spectrum of the inaudible band with its bin width printed, the carrier rows, the log, and the
   coverage line.

## Critical review

- **A microphone that listens in a room is a privacy surface.** This page hears everything in the room, not only the
  band it draws, and the product's promise is that it does not record what it hears. The capture must be bounded to the
  analysis window, nothing must be written to storage, and the page should say so in its own words. That is a decision
  for the owner and it belongs in the study, not in a comment in the driver.
- **The band is at the edge of what a cheap capsule can hear.** Many MEMS microphones roll off steeply above 15 kHz; the
  survey's own numbers (17-22 kHz, roll-off above 17.5 kHz) are the measurement that decides whether this module has a
  subject at all. Without that measurement the page would be a spectrum with nothing in it and no way to tell a quiet
  room from a deaf microphone.
- **Ultrasonic beacons are rare and the false positives are not.** A peak can be a switching supply, a fan, or the
  device's own display backlight. The detector requires a tonal peak that holds its frequency and a modulation pattern;
  anything less is drawn as an unclassified peak, not as a beacon.
- **"This app is sending sounds" is a claim about another application on a phone in the room**, not about this device.
  The page can report a carrier and its timing; it cannot attribute it, and it must not try.
- **The survey's Bruce comparison is the design test.** A mic spectrum is a display; this has to be a detector with a
  verdict and a band-coverage line, or it is the same app with a different skin.

## What ships, and what this document is not

Nothing ships in this commit. A12 is a study with three measured blockers - no microphone in the board schema, no
capture path, no FFT - and one piece that can be built on this box: the detector's arithmetic on a spectrum. The survey's
own condition, "ship only after the mic response is measured", cannot be met here because no board is attached.

This document is not a claim that the hardware cannot do it: the T-Embed CC1101's vendor documentation names a
microphone clock on GPIO39, so the part is there and the tree simply cannot ask for it yet.

## What the page must say it cannot see, in the page's own words

- "microphone response not measured on this board; the band above 17.5 kHz is unverified" - the survey's broken case, and
  the line that has to be replaced by a measurement before the page is claimed.
- "a carrier below the noise floor is not seen" - the absent case, stated rather than implied.
- "nothing recorded: this page analyses a window and forgets it" - the privacy promise, in the page's own voice.
