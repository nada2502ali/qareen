# Hardware verification list

What a real board has to show before these findings can be called closed. Nothing on
this list can be closed from a host build, a compiler, a model checker or a fuzzer:
each one is a claim about a physical part that only a physical part can answer.

No board has been attached to this project at any point. Every other finding in the
register is closed against the source, the host gates, CBMC or the fuzzer, and says so.
These are the ones that stay open with no date, and this file is the answer to "is the
firmware finished": not until each line below has a measurement beside it.

## What a frame proves, and what it does not

A frame is a 32-bit render of the real UI sources against a stubbed HAL with a 2 MB LVGL pool;
it proves what a page looks like at a given offset on a given panel, and nothing about colour,
memory or gesture on the device, which draws 16-bit.

Three axes, and the harness reaches one of them. Colour: `host/render/lv_conf.h` sets
`LV_COLOR_DEPTH 32` while the device runs 16-bit (`sdkconfig`), so a gradient, a dither or a
banding artefact on the device is not in the picture. Memory: the pool is 2 MB on the host and
the device's draw buffers are in PSRAM, so a frame cannot show an allocation that would fail on
the part. Gesture: there is no finger here; a frame shows a state the harness put the page in,
not a state a person reached.

Any sentence in this tree that cites a frame as evidence has to live with that paragraph. Where
one cannot, the citation is the defect, not the frame.

Each entry: the finding, the exact thing to measure, and what a pass looks like. A
measurement that is not written down here did not happen.

**None of these entries can close without a physical board.** This file is a set of measurements to make, not a
set of proofs: nothing in it has been measured, and a reader who takes a line here as evidence has taken the
opposite of what it says.

The checklist, in the order a person should work through it when a device is in hand. Board means the board that
can answer the question; instrument means what has to be in the room; the last column is the one reading that closes
the row.

| Row | Board it needs | Instrument | The one reading that closes it |
|---|---|---|---|
| Q37 | any board with an encoder or a keypad | a finger, and the serial log | with the input disconnected at boot and connected after, one detent or one keypress produces a delivered event and the page moves - no latch, no dead session |
| Q36 | the 16 MB dev board (t-embed-cc1101) | the serial log, and a second copy of the firmware to reflash | every flash pin is refused by name before the write, and the device does not reset and does not lose the filesystem |
| Q644 | t-embed-cc1101, plus the board whose manifest names GPIO 6 | a finger, a meter, the serial log | one detent = one focus step with the indev's own line naming what it delivered; one press activates the focused row; one hold returns; 1379 set through the pad opens the lock and 0000 refuses with the counter walking 4, 3, 2, 1; and each input pin the manifest names reads the same as the schematic |
| Q73 | a keyboard board (m5stack-cardputer) | a finger, a stopwatch, the serial log | a 10 ms, a 30 ms and a 100 ms press register identically with the UI idle and with a frame-heavy app open, ten presses each |
| Q72 | a keyboard board (m5stack-cardputer) | a second machine to type from, the serial log | ten runs of 500 characters with the radio busy, no dropped character, or a drop that is retried and reported |
| Q74 | an encoder board (t-embed-cc1101) | a finger, the serial log | detent count equals clicks felt at slow, normal and fast rates, or the device says it dropped some |
| Q34 | any board with Wi-Fi and BLE | the serial log | the lease counter returns to zero after a stopped scan, no lease is held by a stopped task, and the next scan starts without waiting |
| Q35 | any board with Wi-Fi | the serial log | the counter does not saturate past 255 and a mode change with a lease held either refuses or carries the lease |
| Q24 | every board with a battery | a calibrated voltmeter, the vendor's own tool | the raw ADC value and the voltmeter agree within the manifest's tolerance in three states: charging, idle, under load |
| Q70 | every board with a battery | a calibrated voltmeter, a fixed load | the percentage is monotonic from cutoff to full, 100 at the real top of the curve and 0 at cutoff, and no more than a fifth of the range sits above the voltage a full cell reaches |
| Q63 | a board with two or more I2C devices | a scope, or the device's own frame counter | no probe runs on the UI task: the longest frame stays inside the budget while probes are in flight, and a probe that never answers times out and says so |
| Q66 | a CSI-capable board (any ESP32-S3 here) | a person to walk, a stopwatch | twenty walks detected at a rate the screen states as a probability, and twenty still periods with no false "motion" |

---

## Q24 - the battery ADC channel is hardcoded and its configuration is unchecked

**Measure.** On each board that has a battery, read the raw ADC value on the channel
the board manifest names, and the voltage the vendor's own tool reports for the same
moment, at three states: charging, idle, and under load.

**Pass.** The two numbers agree within the tolerance the manifest declares, on every
board with a battery, and the channel the code reads is the channel the manifest
names. A board with no battery sense reports "no battery", never a plausible voltage.

## Q34 - stopping a Wi-Fi scan releases a radio lease the worker still holds

**Measure.** Start a scan, stop it while the worker is mid-channel-dwell, then start
a BLE scan. Log the lease counter and the holder at every transition.

**Pass.** The counter returns to zero once the worker has actually exited, no lease
is held by a task that has stopped, and the second scan starts without waiting for a
lease that will never be released. Repeat twenty times; a leak shows as a counter that
climbs.

## Q35 - the radio lease counter saturates at 255 and a mode change discards it

**Measure.** Acquire and release leases in a loop past 255, and change Wi-Fi mode while
a lease is held. Read the counter after each step.

**Pass.** The counter never wraps or saturates (it is wide enough or it asserts), a mode
change with a lease held either refuses or carries the lease, and the radio is left in a
state the next user can acquire.

## Q36 - the GPIO HAL will drive any pin, including the flash pins

**Measure.** Attempt a drive on every pin the board exposes plus the pins the flash
uses, and confirm what the part does: the flash keeps working, or the device resets.

**Pass.** Every flash pin is refused before the write, by name, with the refusal visible;
the device does not reset, does not lose the filesystem, and does not brick. A refusal
that happens after the write is not a pass.

## Q37 - one failed input init latches "ready" and the board has no input for the session

**Measure.** Boot with the keypad or encoder disconnected, then connect it, and use it.

**Pass.** The first failed init does not latch: either the input comes up when the part
answers, or the UI says "no input" for the session and stays usable from whatever input
does exist. Silence plus a dead device is a fail.

## Q63 - the Sensors screen blocks the UI while it re-probes the I2C bus

**Measure.** Open Sensors on a board with two or more I2C devices, and time the longest
frame while it probes, with a scope or the device's own frame counter.

**Pass.** No probe runs on the UI task: the longest frame stays inside the frame budget
on every board, the screen paints while probes are in flight, and a probe that never
answers times out and says so rather than freezing the page.

## Q66 - CSI motion detection samples one frame every 500 ms and reports "still" through a walk

**Measure.** Walk past the device at a normal pace with CSI motion detection running,
twenty times, and count detections. Then stand still in the same spot for the same
time, twenty times, and count false detections.

**Pass.** Detection rate on the walk is high enough that the number the screen shows is
honest (the rate is stated on screen as a probability, not a promise), and the false
rate while still is low enough that "still" means still. Both numbers get printed in the
finding's closure note.

## Q70 - the battery map spends half its range above 4.2 V

**Measure.** Discharge a full battery to cutoff at a fixed load, logging raw ADC and a
calibrated voltmeter reading every minute, on every board with a battery.

**Pass.** The mapping from raw to percent is monotonic, reaches 100 at the top of the
real charge curve and 0 at cutoff, and no more than a fifth of the percentage range sits
above the voltage a full cell actually reaches on that board.

## Q72 - the keyboard read drops a key whenever the bus is busy

**Measure.** Type a fixed 500-character string as fast as the keyboard reports, on each
keyboard board, with the radio busy, and diff what the device received.

**Pass.** No dropped characters in ten runs on each board, or a dropped read that is
retried and reported. A dropped key that the UI never mentions is a fail.

## Q73 - the debounce is counted in polls, so a busy UI changes what a press means

**Measure.** Press one key for 10 ms, 30 ms and 100 ms, with the UI idle and with a
frame-heavy app open, and record which presses register.

**Pass.** The same physical press registers the same way whether the UI is idle or busy:
the debounce is counted in time, not in polls. Ten presses at each duration, both
conditions.

## Q74 - a fast turn of the encoder is counted as one detent

**Measure.** Turn the encoder at a slow, a normal and a fast rate, and count detents
against the physical clicks felt.

**Pass.** The count matches the clicks at every rate, or the device says it dropped
some. A fast turn that silently counts as one detent is a fail.

---

## The 4 MB class - the measured image size on a 4 MB part

Not a hardware entry: this one is measured, on a compiler. `sdkconfig.4mb` plus `partitions_4mb.csv` builds the tree
for a 4 MB part - A/B, no storage volume, two slots of 2,031,616 bytes - and the result is **1,738,880 bytes**
(build4/qareen.bin). That leaves 292,736 bytes of headroom today, and 30,592 bytes of headroom after the
262,144-byte growth budget the image-fit gate refuses on; the second number is what is left once the budget is
spent, not headroom in its own right.

**What this is not.** It is not a build of the board the table calls `S3_supermini_madara`, and the number must not be
read as one. It is the 4 MB class, built with the generic safe-S3 profile and no panel driver, and it says what a
4 MB A/B device has room for. The board's own build needs a pin map that the hardware cannot currently supply: see
Q650 for the conflict, and the two figures above are to be replaced with the board's own when that is settled.

**What the numbers are attributed to.** The flash size and the vendor partition table behind the 4 MB row come from
BruceDevices/firmware at commit `2b6ba4d`: `boards/S3_supermini_madara/S3_supermini_madara.ini`, verified
byte-identical by sha256 against the research copy, with `custom_4Mb_full.csv` at the repo root at the same commit.
So the figures are attributed to a file. The hardware is not: "Madara" appears twice in that tree - the DEVICE_NAME
line and a commented environment list at platformio.ini:98 - with no vendor link, no board README and no board JSON,
and the pin assignment in that ini contradicts the module pinout (Q650). A number attributed to a file whose board
cannot be identified is a 4 MB number, not that board's number.

## Q644 - every input-path row in the register is a harness frame, not a board proof

**Why this is here rather than in the closed rows.** The lock took no input (Q635, closed), hold through the indev (Q582, closed),
a switch's press reaching the focused widget (Q554, closed), the encoder's cycle (Q552, closed and Q524, closed), turning the mission
pages (Q613, closed) and typed input (Q460, closed) are all closed, and every one of them is closed on a frame from the host render
harness or on a host suite that compiles the same C against a stub HAL. `test_lock_wiring.c` (Q285, closed) walks the real
path in a host process, which is a real path in the source and not a wire. A frame-class proof shows the logic and
the drawing; it cannot show that the encoder's two lines are on the pins the board manifest names, that a detent
reaches the driver on silicon, that a press line arrives at all, or that the user button on GPIO 6 is the pin the
manifest declares. A simulator pass is the same class of proof and is never a board proof: it shows input behaviour
against a model of the board, and the model is the thing in question.

**Measure.** On each board that has an encoder, a keypad or a user button: turn one detent and read the indev's own
log line for what it delivered; press once on a focused row; hold past the threshold; and set 1379 through the
lock's pad, lock, then enter it. Separately, with a meter on the board, confirm the pin the manifest names for each
input line is the pin the schematic and the vendor's pinout give, and that the other side of the switch or the
encoder's common is where the manifest says.

**Pass.** One detent moves the focus exactly one step and the log names the input kind and a delivered event; one
press activates the focused row; one hold returns from a page; 1379 set through the pad opens the lock and 0000
against it refuses with the counter walking; and every input pin the manifest names agrees with the schematic. The
board and the run are recorded here. Until then the input rows stay as they are - closed on what a frame can show,
with the wiring unverified - and no row may be restated as a board proof.

## Also needs a board, outside the register

The panel and radio bring-up (Q01 closed, Q02 closed, Q03 closed) is closed against the source and the host
gates, but the first real boot on each board is still the only thing that proves the
panel comes up, the PSRAM allocation holds, and the two SPI2 configurations agree on
hardware. That check belongs on the bench day even though the finding is closed.
