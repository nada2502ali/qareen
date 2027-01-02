# A10 SUB-GHZ WATCH: study, plan, critical review

Section 5.2, A10. Job 5: "what is transmitting in my bands?" The survey's shape: a hopping survey of the CC1101's three
windows with a burst log - frequency estimate, RSSI, duration, repetition interval and a modulation guess from the
demodulated envelope - plus a learn mode that records a named transmitter so later bursts read "yours" or "not yours",
and the spectrum and waterfall views from the 8 December list drawn as views inside this app. Receive only: no
capture-to-replay, no transmitter, no jammer.

The survey's own verdict line is "build after the CC1101 driver lands". This document measures what the tree has against
that condition, because the first question is not what the page should say but whether anything can be heard at all.

## What the tree has, measured on 2027-01-02 at c4ed6a72

- **The part is probed, and only read.** `hb_hal_board.c` adds the SPI device at 1 MHz, mode 0, on the manifest's
  `radio_cs`, and reads the CC1101's VERSION register (0x31) at line 181, accepting 0x04..0x24 as a CC1101 and adding
  module `rf`. The helper beside it is `cc1101_read_reg()` and there is no write function anywhere in the tree.
- **The HAL answers a status and nothing else.** `hb_hal_subghz_present()` is `module_present("rf")`;
  `hb_hal_subghz_status()` returns the sentence "CC1101 answers on SPI, no receive path yet" on both the device and the
  host path. Those are the whole of `hb_hal.h`'s sub-GHz surface.
- **The page exists and says so.** `app_subghz.c` is 526 lines, two pages: "THE 433 BAND" draws the frame a trace will
  be read in and the threshold rule, and "TUNED TO 433" draws a gauge whose own comment says it is "a number that was
  set and not a number that was read". The file's header says the receive path is not written and that there is no tune
  call in the HAL, and the footer deliberately does not say TURN TUNE for that reason.
- **The capability is declared.** `hb_caps.c` gates the app id `subghz` on `HB_DEV_CC1101`, so a board without the part
  does not offer the page.
- **The radio is leased.** `hb_hal_radio_acquire(..., HB_RADIO_SUBGHZ, HB_EFFECT_RADIO_RX, ...)` exists and is the same
  shape A7 and A9 use; nothing in the sub-GHz path takes it yet.

## What the tree does not have, measured

- **No receive path of any kind.** No register write, no strobe, no channel programming, no RSSI read, no GDO wiring, no
  asynchronous serial mode. Measured by searching `components/` for `cc1101`, `subghz` and `SX1262`: the only writes on
  that bus are `spi_device_transmit` calls that send a read header and one zero byte.
- **No burst, envelope or interval type.** No `hb_burst`, no envelope buffer, no repetition-interval estimator, no learn
  mode table. The words "burst" in the tree belong to `hb_deauth` (a Wi-Fi deauthentication burst) and mean something
  else.
- **No sub-GHz band table in the region policy.** `hb_region.h` carries the 2.4 GHz channel bounds and the band a
  receive sweep may hop through; nothing carries 300-348 / 387-464 / 779-928 MHz, so a sub-GHz sweep has no bounds to
  be held to and the "absent outside these windows" sentence has nothing behind it yet.
- **No spectrum or waterfall.** Nothing in `src/ui` draws a spectrum; the sheet's two sub-GHz pages are the frame and
  the gauge.

## The instrument question, which decides the module

A burst log needs four numbers per burst: when, how strong, how long, and what shape. The CC1101 gives all four, but
only through registers the tree cannot write:

- **when** - the device's own clock, which the tree has;
- **how strong** - the RSSI register (0x34), readable through the existing helper, so this one is available today;
- **how long and what shape** - the demodulated envelope on GDO0/GDO2 in asynchronous serial mode, which needs the
  part's IOCFG registers written and the pin routed to an input capture. That is the receive path.

So the honest split is: the RSSI half is reachable with the code that exists, and everything that makes a burst a burst
is behind the driver. A page that drew a burst list today would draw rows nothing produced, which is the failure this
project has already paid for twice: A7's four defence pages photographed empty for weeks, and A8's BLE half, where the
answer was a coverage line and a queue row rather than a flag nobody could see arrive.

## The effect, decided

`HB_EFFECT_RADIO_RX` and nothing else. A sub-GHz transmitter on this part is one register write away and the tree will
not have one: the driver this document asks for writes channel, mode and filter registers, and the design rule for it is
that no code path writes TX. That rule is stated here so the driver's review has something to hold it to.

## Plan, in the order the dependencies allow

1. **The driver, and it is the blocker.** `hb_hal_subghz.c` grows `hb_hal_subghz_tune(khz)` (frequency synthesizer
   registers for the three windows), `hb_hal_subghz_rx(on)` (MCSMISC2, PKTCTRL, IOCFG for asynchronous serial mode,
   `SRX`/`SIDLE` strobes), `hb_hal_subghz_rssi()` and `hb_hal_subghz_burst(cb, window_ms)` which delivers one descriptor
   per burst: start time, RSSI, duration, and the envelope as a bounded sample buffer. The band bounds come from a new
   `hb_region` sub-GHz table, so the sweep cannot hop outside the windows the survey names. Every function is
   receive-only and the file carries the sentence that says so.
2. **The core, which does not need the radio.** `hb_burst.c`: the descriptor type, the modulation guess from the
   envelope (OOK's two-level histogram against FSK's spread), the repetition interval from successive bursts of the same
   fingerprint, and the learn table - a named fingerprint that later bursts are matched against. All of it is arithmetic
   on a descriptor, so a host test feeds synthetic envelopes and the classifier is proved without a board. This is the
   part that can land before the driver and should.
3. **The page, only when the driver feeds it.** The burst list ("unknown, 433.92 MHz, repeats every 48 s"), the learn
   row, the spectrum view with its dwell and step printed, and the coverage line. Its empty state is "no burst in the
   window", and the state for a part that did not answer is FAILED naming the driver, not an empty spectrum - the
   survey's own broken case.
4. **The queue row** for the driver, filed now, with the survey's condition written on it: A10's page waits on
   `hb_hal_subghz_burst()` existing and being fed by a part that answers.

## Critical review

- **A modulation guess from an envelope is weak and must be drawn as a guess.** OOK and FSK look alike at low SNR, and a
  part whose AGC has not settled makes both look like noise. The page's row says "guess" and the log keeps the envelope
  that produced it; a burst classified with low confidence is drawn as unclassified rather than forced into a class.
- **The repetition interval needs a fingerprint that survives a hop.** A door sensor repeats its frame every 48 s, and a
  survey that hops three windows sees it once per pass at best. The interval is therefore only claimed when two bursts
  match on modulation, duration within tolerance and RSSI within a few dB; otherwise the row says "seen once".
- **The 300-348 MHz window overlaps services this product must not survey for its own sake.** The region table is what
  holds the sweep to the windows, and a region that does not permit one of them drops it rather than hopping anyway.
- **Learn mode is a memory of a transmitter, not of a person.** It stores a fingerprint and a name the operator typed;
  the page never says "your neighbour's key", it says "yours" or "not yours", which is what the survey asks for and all
  a fingerprint can support.
- **The spectrum view is a measurement too.** Its dwell and step are printed on screen because a spectrum whose axes are
  not on it is a picture of a shape rather than a reading; a view that cannot print them does not ship.
- **No transmitter, ever.** Stated above and worth repeating: the offensive half of the tool that shares this chip is
  removed, not gated.

## What ships, and what this document is not

Nothing in this commit ships a page. What this study establishes is that A10's page cannot be honest before the driver
exists, that the driver is a receive-only register path with a band table behind it, and that the classifier, the
interval estimator and the learn table are arithmetic that can be built and proved on this box first. The next unit is
`hb_burst.c` with its suite; the page follows the driver, and the driver is the queue row.

This document is not a claim that the part cannot receive: it is a claim about what the tree can ask it, which today is
one VERSION register.

## What the page must say it cannot see, in the page's own words

- "no receive path in this build" - the state a board with the part draws today, naming the driver rather than an empty
  spectrum.
- "outside 300-348, 387-464 and 779-928 MHz nothing is heard" - the windows are the sweep's bounds and the page says so.
- "a burst shorter than the dwell is not seen" - the dwell is the instrument's resolution and the page prints it.
