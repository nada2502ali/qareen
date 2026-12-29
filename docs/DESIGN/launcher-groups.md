# The launcher's groups: study, plan and critical review

He asked for the twenty apps to be grouped and tidied ("اجمعهم و ظبطهم"), and then for a full check. This is the study
for the grouping; the check is its own pass.

## What the tree has, measured

Every app already carries a category: `hb_app_cat_t cat` on the registration struct in `hb_app.h`, read by `hb_cat_name()`
and by the console's `apps` command, and ignored by the launcher. The five values in the tree today are LAB (7),
DEFENSIVE (7), OFFENSIVE (2), SYSTEM (3) and HARDENING (1 - logs alone). The launcher pages a flat list in registration
order, four cards a page (`LC_CARD_MIN_W`, `s_per_page`), so twenty apps are five pages of four with no name on any of
them beyond "2 of 5".

## The categories, decided

Four, in plain English, because his rule for this device is plain English:

- **RADIO**, 5: BLE, Sub-GHz, NFC, IR, Wi-Fi. What a radio does, and every one of them takes the radio.
- **TOOLS**, 2: Pins, Sensors. On-board parts that are not radios.
- **DEFENCE**, 8: Deauth watch, Rogue AP, Fake AP Storm, Neighbourhood, Movement, Monitor, Defense, Asset Recon.
- **SYSTEM**, 5: Files, Settings, Console, Logs, Missions.

Two moves decided the split, and both are argued from what the code does rather than from the old label:

- **OFFENSIVE does not ship.** On 21 Dec he ordered the offence removed from this firmware. The two apps that carried
  the label are not offence: `app_mission.c` installs the scope token, records the confirmation and keeps the evidence,
  and calls no radio and no network; `app_recon.c` holds three fixed candidate addresses and evaluates each against the
  confirmed scope, and calls no radio and no network either. One issues the authorisation and the other checks a target
  against it. Missions goes to SYSTEM - a person looking for authorisation and evidence looks in the system pages, and a
  defence page nine tiles long makes the eight that watch something harder to find. Asset Recon stays in DEFENCE with
  its tile saying it needs a scope and an arming, because it is about a target.
- **LAB was doing two jobs** and is split into RADIO and TOOLS. Pins and Sensors are not radios, and a group called LAB
  holding both is the untidiness he asked to have tidied.

## Plan

1. The enum becomes RADIO, TOOLS, DEFENCE, SYSTEM - four values, no aliases. `hb_cat_name()` returns those words.
2. Every registration's `.cat` moves to its new group: twenty lines, one per app, and the compiler finds the ones that
   still name a value that no longer exists.
3. The launcher pages by group: RADIO 2 pages of four, TOOLS 1, DEFENCE 2, SYSTEM 2 - seven pages where there are five.
   The head's position word becomes the group's name, the counter counts inside the group, and the knob still walks all
   seven pages in order, so one gesture still does the whole job.
4. Frames: a launcher frame per page on five boards, which is seven frames per board where there are five today, and
   the group name is asserted in the frame record rather than read by eye.

## Critical review

- **A page per group is not a page per group when a group has nine apps.** DEFENCE holds eight, so it is two pages and
  the head must say which half. The counter counts inside the group ("1 of 2"), and the group name is the same on both
  pages - the two facts a person needs to know where they are.
- **The knob must not become two gestures.** If the knob walked groups and a second control walked pages, the launcher
  would need a control it does not have on the smallest board. Seven pages in one order is the shape that fits.
- **The empty group is a state.** A group with no available app (every app in it gated, or a build without it) must not
  draw an empty page: the page count is computed from what is available, as it is now, and a group with nothing in it
  is not a page.
- **A name is a promise.** RADIO promises every app in it uses a radio; DEFENCE promises every app in it watches
  something - and Movement, Monitor and Defense do not all watch. The tile's own line is where that is answered, and
  the group name is a place to look, not a claim about each app.
- **The frames are the proof.** `hidden-content`, `scroll_pages.txt` and the populated-frame rule apply: the launcher
  has no capture to populate, but a group name that is drawn and a counter that is right are facts the frame record
  can carry, and a page whose head says nothing about its group fails.

## What ships and what does not

Ships: four groups, the split of LAB, the launcher paging by group with the group's name in the head, and a frame per
page on five boards. Does not ship: renaming any app, moving any app between groups after this pass, or a second
control for groups. The check he asked for is a separate pass on the tree this lands on.
