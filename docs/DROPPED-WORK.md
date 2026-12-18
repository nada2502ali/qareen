# Dropped work: what was promised and never delivered

Generated from three sources, not from recollection: the register's open rows (docs/AUDIT/register-open.txt),
the queue's numbered items and their own state lines (docs/PLAN/QUEUE.md), and the sheet's 35 screens measured
against the pages the tree draws (host/tools/sheet/compare.py, branch ui/sheet-launcher at 99fe6d7f).

Class, and the rule used for it: **addition** = promised and does not exist at all; **improvement** = exists but
not to the standard promised; **modification** = exists and works and must change (copy, wording, a rule).

## Counts

| what | promised | delivered | dropped |
| --- | --- | --- | --- |
| the sheet's screens | 35 | 0 | 35 |
| the queue's numbered items | 45 | 19 | 26 |
| the register's open rows | - | - | 268 |

By band, the queue's dropped items are not this week's work: band 1 has 11 items and all 11 are closed. What is
open is band 2 (10, needs his decision), band 4 (11, features), band 5 (3, needs a card) and band 6 (2, verification
owed). So the queue's dropped work is waiting on him or on hardware, not on the builder.

## 1. The sheet's screens (addition or improvement, named)

| n | screen | class | difference |
| --- | --- | --- | --- |
| 3 | Launcher, page 2 of 4 | addition | no page at all |
| 4 | Launcher, page 3 of 4 | addition | no page at all |
| 5 | Launcher, page 4 of 4 | addition | no page at all |
| 17 | Confirm | addition | no page at all |
| 18 | Stopped | addition | no page at all |
| 25 | Trust a key | addition | no page at all |
| 26 | A different key | addition | no page at all |
| 27 | The permit | addition | no page at all |
| 28 | The logbook | addition | no page at all |
| 33 | About | addition | no page at all |
| 34 | Radio busy | addition | no page at all |
| 35 | Board and modules | addition | no page at all |
| 9 | Sub-GHz: tuned to 433 | improvement | page exists, its own state has no frame |
| 1 | Start-up check | improvement | 36 named differences against the sheet |
| 2 | Launcher, page 1 of 4 | improvement | 33 named differences against the sheet |
| 6 | Wi-Fi: networks found | improvement | 81 named differences against the sheet |
| 7 | BLE: advertisers nearby | improvement | 69 named differences against the sheet |
| 8 | Sub-GHz: the band and the rule | improvement | 33 named differences against the sheet |
| 10 | NFC: the reader and what it cannot do | improvement | 41 named differences against the sheet |
| 11 | Infrared: a code to send | improvement | 49 named differences against the sheet |
| 12 | Pins: what is claimed | improvement | 61 named differences against the sheet |
| 13 | Sensors: what answers on the bus | improvement | 57 named differences against the sheet |
| 14 | Defence: what the watch runs | improvement | 91 named differences against the sheet |
| 15 | Movement from Wi-Fi echoes | improvement | 51 named differences against the sheet |
| 16 | What the board reports | improvement | 85 named differences against the sheet |
| 19 | Asset recon: a target against the scope | improvement | 53 named differences against the sheet |
| 20 | Files: the volume it is on | improvement | 119 named differences against the sheet |
| 21 | What got written | improvement | 77 named differences against the sheet |
| 22 | Console | improvement | 37 named differences against the sheet |
| 23 | Settings | improvement | 157 named differences against the sheet |
| 24 | Lock | improvement | 36 named differences against the sheet |
| 29 | Who may write | improvement | 43 named differences against the sheet |
| 30 | Wrong PIN | improvement | 38 named differences against the sheet |
| 31 | Is the software untouched | improvement | 26 named differences against the sheet |
| 32 | The claims register | improvement | 197 named differences against the sheet |

## 2. The queue's items with no closed state (addition or improvement, named)

| band | item | class |
| --- | --- | --- |
| 2 | 14. The provisioning station. | improvement |
| 2 | 15. A signature on the evidence head. | improvement |
| 2 | 16. Card writes from the network: a token or not. | improvement |
| 2 | 17. What the Evidence button records. | improvement |
| 2 | 18. Where the manifest lives (Q96). | improvement |
| 2 | 19. State before prose on every app page. | improvement |
| 2 | 20. A badge only where the tile's state differs from the screen's. | improvement |
| 2 | 21. One footer shape on every panel. | improvement |
| 2 | 22. The launcher at 240x135 is a list, not a grid. | improvement |
| 2 | 23. The reference's remaining patterns, in its own order. | improvement |
| 4 | 24. The Sub-GHz receive path. | improvement |
| 4 | 25. The card and the Terminal. | improvement |
| 4 | 26. The comparison block. | improvement |
| 5 | 27. Q279's six measurements. | improvement |
| 5 | 28. The eleven hardware rows. | improvement |
| 5 | 29. First boot on each board. | improvement |
| 6 | 30. The residual and unverified rows. | improvement |
| 6 | 31. A radio owner on the two small panels, as a design choice. | improvement |
| 4 | 34. The first action button in the tree. | improvement |
| 4 | 37. The 49 fields nothing reads. | improvement |
| 4 | 39. No suite can install a signed token, so two refusals cannot be told apart. | improvement |
| 4 | 40. A two-phase checkpoint: the device writes the head, the station returns a signature. | improvement |
| 4 | 41. FAT gives no directory fsync, so a checkpoint rename can be lost after the data lands. | improvement |
| 4 | 42. The sweep is not in the push set, so a check that lives there does not run. | improvement |
| 4 | 43. Twenty-one checkers have no negative control. | improvement |
| 4 | 45. A band can be taller than the ink it draws, and no frame rule says so. | improvement |

## 3. The register's open rows, by class (modification where the row is a rule, improvement otherwise)

### frame - 20 rows, class improvement

- Q480 (improvement): the scope lifecycle is absent from the chain but the chain carries the scope on every action, so the check's claim is wider than the gap: check_scope_
- Q495 (improvement): the frame record cannot tell a label cut above the top of the panel from one cut below the fold, and T13 says the same words for both: the lock card's
- Q496 (improvement): no frame the sweep renders is at a non-zero page offset, so the renderer's page_scroll field has never been observed carrying anything but 0: 240 of 2
- Q574 (improvement): the launcher truncates instead of paging: shown = min(total, capacity) bounds the tile loop, the band cannot scroll and the rail's clickable flag is c
- Q599 (improvement): a frame can record hidden:0 while its content is clipped: the caveat page of the mission split drew the 180 px token caveat and a 22 px nav row in a b
- Q611 (improvement): the capability register hides content past the bottom of the frame and now measures it: hb_app_measure_overflow() runs on the register's three pages a
- Q614 (improvement): the app pages on the cardputer hide content behind a scroll and hold nothing a key can reach: app-defense 91 px, app-files 301, app-ir 82, app-logs 13
- Q616 (improvement): a press that rebuilds a page left the page's own timers writing through objects that were gone: with the driven probe on, eight of the twenty-nine she
- Q617 (improvement): the scroll handoff could not happen on any page, for three reasons found in order: the sign was inverted and lv_obj_scroll_by() does not clamp, so a p
- Q618 (improvement): a navigation event that reaches a page on an input path that cannot use it is thrown away in silence instead of being handed off or refused. Four inst
- Q630 (improvement): check_ui_copy read only a frame's texts list, so every word drawn inside a badge or a cell - recorded as a rect - was invisible to it: the launcher an
- Q631 (improvement): the launcher and the lock screen draw a truncated "UNPROV" badge on every board, and the state word does not fit the tile: PROVEN, NOT VERIFIED, UNPRO
- Q633 (improvement): item 9 of UI-COPY-01 calls the terminal caret a typo. It is not drawn by this tree: the input line is an LVGL text area (app_terminal.c:204-211) and t
- Q701 (improvement): the launcher badge draws the truncated word UNPROV on three tiles on every board, because hb_toolkit.c shortens the badge to the short form when the f
- Q703 (improvement): a press on a page's action button kills the binary on t-deck: with the ring on POLL TAG, one press and about forty ticks later the process dies (rc 13
- Q711 (improvement): a page that is built while it is hidden puts its buttons into the input group, so from boot the cycle held eight ON/OFF toggles and a SET button no pe
- Q715 (improvement): the terminal's output label is not held to the space it has: on t-embed-cc1101 the label's own box is 255 px (17 lines of 15) while 68 px is visible, 
- Q719 (improvement): the launcher's tiles stay in the input cycle while another page is up: with settings on the glass the cycle holds 51 objects of which 47 are visible, 
- Q725 (improvement): the Wi-Fi page could not be left in a state a person can use: press Scan and it sits in STOPPING for ever, taking no input, and needs a power cycle. T
- Q728 (improvement): the settings body has no room for one more row on a 170 px panel: adding the permissions detail line put it 2 px past its box and the scrollbar check 

### none - 2 rows, class improvement

- Q279 (improvement): the measurement half of the old Q279: whether a log line survives a power cut - the writer reaches the card through fflush and the FAT driver's write-
- Q590 (improvement): a device provisioned on first use does not say so: hb_trust_offer writes the fingerprint before it accepts, so the record holds that this device was t

### read - 234 rows, class improvement

- Q313 (improvement): LAYOUT.md lists sweep rules that do not run
- Q316 (improvement): C30's Why says a scope cannot be created from inside one
- Q317 (improvement): FAILURE-CHECKLIST marks the web interface protected on a false premise
- Q318 (improvement): FAILURE-CHECKLIST counts capabilities the tree does not have
- Q319 (improvement): FEATURE-INVENTORY lists Mission functions that do not exist
- Q322 (improvement): record_decision() is defined where nothing outside can reach it
- Q323 (improvement): the tracked repo graph still names the old record key
- Q324 (improvement): settings permission labels are drawn under the wrong chips
- Q326 (improvement): the twin-baseline rule can never fire: its setter has no caller
- Q328 (improvement): the PIN proof for lock clear lives in its only caller
- Q332 (improvement): the Spleen correction reached the docs and not the theme
- Q333 (improvement): hb_console_line is written and has no caller in any harness
- Q334 (improvement): the mutation suite never asserts a refusal string
- Q335 (improvement): the CBMC harnesses sit outside the compile gate
- Q342 (improvement): sub-GHz capability names SX1262 where the profile has none PARTIAL at this tree: the gate now names HB_DEV_CC1101 (hb_caps.c:14), so the Sub-GHz Lab i
- Q343 (improvement): s_host is the harness's board table, not the device's CLOSED: the table is deleted and the harness answers from the generated profile table (check_board_one_table.py holds it)
- Q344 (improvement): hidden networks are switched off in the scan config
- Q345 (improvement): three figures in CLAIMS/C05 that the tree contradicts
- Q346 (improvement): RECOVERY lists 7 of the 14 console commands
- Q347 (improvement): RECOVERY says erase-flash clears the case id; it is not persisted
- Q348 (improvement): RECOVERY's hazard note is stale and cites the wrong M2
- Q350 (improvement): the band lights radio glyphs from state, never from the owner it names
- Q351 (improvement): a refused START is silent on screen
- Q354 (improvement): a refusal the operator cannot see is a log entry, not a refusal
- Q355 (improvement): the sweep never sets HB_HOLD_RADIO, so its 0-failed cannot see the band
- Q356 (improvement): a frame can be rendered for a panel no board has
- Q357 (improvement): the baseline effect and its setter are declared and connected to nothing
- Q358 (improvement): the queue document cannot be counted one way (37 headers, 31 highest number, 3 done)
- Q359 (improvement): the management token is permanent: one writer, no rotation, no expiry, and now a gate authority
- Q360 (improvement): the class: a record true when written may mislead when read; one closure per effect
- Q363 (improvement): the "Out of scope" figure on Mission Center counts the recon page's own demo calls, and an unconfirmed scope is never counted
- Q365 (improvement): Settings discards hb_config_set_i32's result: a failed preference write has no channel to the operator
- Q366 (improvement): hb_config has no suite and the only implementation any test runs is a RAM map: the NVS read-back has never round-tripped
- Q367 (improvement): the console and the scope module have never been compiled together; each is tested against a stand-in for the other, so the install-failure branch and
- Q368 (improvement): the app manager has no unit suite; the render harness asserts its lifecycle but cannot reach the permission, scope, start-failure or crash branches
- Q372 (improvement): a wall token that also carries a session cap is enforced at both bounds but displayed and held at the cap alone, so the screen shows the later end whi
- Q374 (improvement): the join stores sta_ssid and nothing reads it; the join state is RAM-only and the accessors that would report it have no caller, so a join does not su
- Q380 (improvement): hb_result_str (hb_types.h:191) and hb_label_needs_two (hb_toolkit.h:51) are declared in public headers and defined nowhere; a caller compiles and fail
- Q381 (improvement): hb_claim_t is an enum in hb_claim.h and a struct in hb_claims.h, so no translation unit can include both; the claim-level mapping and the claim regist
- Q382 (improvement): hb_console.h says the one command that changes the device needs the PIN; the code requires the PIN only when one is set, and scope, reboot and the rad
- Q387 (improvement): the capture format in hb_store.c is compiled in and unreachable; the captures the device writes do not use it, so the code reads as a claim that captu
- Q388 (improvement): wifi_up is set once from a HAL function that never answers UNAVAILABLE, so the status strip's WiFi dot is always lit and the SNTP gate never gates; no
- Q389 (improvement): no timezone is ever set, so the clock shows UTC and nothing on the screen or in the record says which zone it is
- Q393 (improvement): the boot fault sentence is 756 px wide in a 158 px line, so the operator reads "the settings store did no..." - the loss is cut off on every 170 px bo
- Q395 (improvement): the refusal page's fallback axes line reads OBSERVED NONE / CONFIRM NONE for an app that never started - absence of a run shown as a result
- Q397 (improvement): `hb_rule_false_positives()` (`hb_detect.c:621-628`) holds the false-positive caveat for every detection rule and nothing calls it, so the device can p
- Q398 (improvement): `hb_event_subscribe()`/`hb_event_unsubscribe()` (`hb_event.c:36,48`) have no caller: the queue, the dispatch task and the drop counter all run, and ev
- Q399 (improvement): `hb_perm_revoke_all()` (`hb_perm.c:54-62`) is complete, persists and logs, and has no caller: there is no revoke-everything action in the console or i
- Q400 (improvement): `hb_app_note_crash()` (`hb_app.c:235`) has no caller, so `s_crashes` is always 0, `hb_app_crashes()` (`:233`) reads it for nobody, and the restart-onc
- Q402 (improvement): `hb_netmgr_joined()` and `hb_netmgr_ip()` (`hb_netmgr.c:170-171`) have no caller: the network manager's state has no consumer, which is why a separate
- Q403 (improvement): `partitions.csv` has no `nvs_keys` partition, so NVS encryption cannot be turned on by configuration alone, and with `# CONFIG_BOOTLOADER_APP_ROLLBACK
- Q404 (improvement): a generated `sdkconfig` (1401 lines, absent from `.gitignore`) is committed and is the file the build reads, while the reviewed `sdkconfig.defaults` h
- Q405 (improvement): no provisioning path for a key exists: `hb_keys.h:11-12` describes an unprovisioned device that refuses, and `hb_crypto.c:50-54` returns 0 uncondition
- Q406 (improvement): a capability refusal names what is missing and never where to grant it: `hb_console.c:243` prints `refused: capability not granted` from `hb_gate.h:26
- Q407 (improvement): `stop_cb` (`app_wifi.c:232-240`) sets IDLE and releases the radio while `work()` is still blocked inside `hb_hal_wifi_scan` (`:107-109`); the worker t
- Q410 (improvement): the BLE stack is built with all four NimBLE roles (`sdkconfig:731-734`) for a product that only observes
- Q411 (improvement): the shipped build is bound to one board: `CONFIG_HB_BOARD_T_EMBED_CC1101=y` (`sdkconfig:603`) with every other profile `is not set`, in a committed `s
- Q412 (improvement): two 6 MB app slots and an `otadata` partition exist for a device with no OTA and no rollback (`partitions.csv`, `# CONFIG_BOOTLOADER_APP_ROLLBACK_ENAB
- Q413 (improvement): two independent beacon/SSID walkers over one shared RSN parser (`app_defense.c:104-133`, `hb_detect.c` around `:574`): a fix to one is not a fix to th
- Q415 (improvement): every CI action is pinned to a major tag and not a commit (`build.yml:21,38,54,58`, `code-graph.yml:23,27,31`, `gates.yml:17,29,50,60`, `pages.yml:30`
- Q417 (improvement): no call site of `hb_effect_run_gated()` passes a non-zero target (`screen_settings.c:56`, `hb_baseline.c:46`, `hb_console.c:241`, `app_gpio.c:117`, `h
- Q419 (improvement): a four-digit PIN (`hb_lock.h:13`), one `mbedtls_sha256` over salt and PIN with no iteration (`hb_lock.c:23-29`), and no auto-relock anywhere in the tr
- Q420 (improvement): `hb_netmgr_join()` sets `s_joined = true` at `:158` on `wifi_start` alone with no association event, and `s_ip` is `"--"` at `:16` and never written, 
- Q424 (improvement): `hb_hal_wifi_results()` (`hb_hal_wifi.c:186-196`) keeps the first `max` records in driver order with no dedupe, history or dropped count, and the app 
- Q425 (improvement): the launcher silently drops apps past capacity and cannot scroll: `shown = min(total, capacity)` at `screen_home.c:123` with the tile loop stopping th
- Q427 (improvement): every user-visible string in `src/ui` and `src/apps` is an English literal with no indirection and no locale, on a device aimed at an Arabic-speaking 
- Q429 (improvement): the GPIO app is offered on every board and can never act: `role_pin()` returns -1 by design (`hb_hal_pins.c:102-106`), `hb_hal_pin_role_exists()` (`:1
- Q430 (improvement): Recon evaluates three hardcoded addresses and nothing else: `app_recon.c:15-19` `const char *cand[3] = { "192.168.1.10", "192.168.1.254", "10.0.0.5" }
- Q431 (improvement): the host build returns the store key and the development key in the same list (`hb_crypto.c:43-63`: the store entry first, then `#ifdef HB_HOST_BUILD`
- Q432 (improvement): every scan that succeeds is counted as a crash: `task_exited()` counts `!t->cancel` (`app_wifi.c:119-122`, `app_ble.c:22-26`) and both bodies return n
- Q433 (improvement): `on_exit` is called before `running` is cleared (`hb_task.c:15-16`), so the restart-once path in `hb_app_note_crash` launches while the task still rea
- Q436 (improvement): the queue header's commit stamp is not compared by anything: `gen_counts.py` used to normalise a stamp away before comparing and its register half has
- Q439 (improvement): `host/tests/check_console.py` reads the console help from `hb_console.c` alone and finds it only inside a function headed `static void help(void)`; th
- Q440 (improvement): `hb_hal_radio_acquire` asks the gate with `HB_AUTH_SCOPE_TOKEN` hardcoded (`hb_radio.c:161`) and the gate applies the scope checks to a passive effect
- Q441 (improvement): two headers define `hb_claim_t` differently - `hb_claim.h:11-17` the detection-confidence enum, `hb_claims.h:62-66` the claim-register row struct - an
- Q442 (improvement): gates that count their own input pass at zero: `make tests TEST_SRC=` prints `tests: 0 of 0 suites ran, 0 failed, 0 skipped` and exits 0, `check_relea
- Q443 (improvement): `check_callers.py` exits 1 on the unmodified tree at all three commits - `hb_event_subscribe`, `hb_event_unsubscribe`, `hb_trust_replace`, `hb_boot_fa
- Q445 (improvement): `sweep.sh:336` reports `Q299 the formatted-storage settings frame was refused` whenever `./render 07-settings` exits non-zero, but the renderer draws 
- Q446 (improvement): `sweep.sh:414-418` fails when no frame lost anything (`FAIL: the fit note has no natural witness`), so the gate passes only while a layout defect exis
- Q447 (improvement): `hb_radio.c:168-175` exempts `HB_EFFECT_RADIO_RX` from the gate at the call site, while `hb_gate.h` (unchanged) still lists it under `HB_AUTH_SCOPE_TO
- Q449 (improvement): `write_record` is inside `#ifndef HB_HOST_BUILD` (`hb_effect.c:80-86`), so under the host build every record path - `hb_effect_record` and `hb_effect_
- Q452 (improvement): IR is claimed on two boards and cannot be probed on either: `boards/manifests/cardputer.json:20` and `boards/manifests/t-embed-cc1101.json:23` both li
- Q453 (improvement): the stale-binary gate refuses a frame only when a file ending in `.c` is newer than the binary (`main_render.c:355`, `note_source` walking `../../comp
- Q454 (improvement): `docs/AUDIT/register-open.txt:2` states `measured at 3ebb9f9: 140 open, counted from the rows below, never carried forward`, and the file carries 141 
- Q455 (improvement): no frame in the tree shows a device whose storage failed: `s_st.sd_ok` is `hb_hal_storage_mounted()` (`hb_sys.c:73,106`), the device answers with a re
- Q456 (improvement): the header's storage tag is drawn and not recorded: `hb_toolkit.c:456-462` draws `FAT` into the layer and calls `hb_lay_add("header.fat", &a3, fat_w, 
- Q457 (improvement): every permission row on the settings page is unreadable on the three 170x320 boards: the value chip is drawn at a fixed x and the label runs under it,
- Q458 (improvement): the fail copy asks for something the firmware cannot honour: `insert a card, power cycle` (`screen_boot.c:108`) while the only storage the firmware mo
- Q459 (improvement): the renderer refuses to render when any `.c` anywhere under `components/qareen` is newer than the binary, including files the host build does not comp
- Q461 (improvement): the record carries two populations of drawn strings and the overlap rule reads one of them: on `01-launcher` the `texts` array is empty on the cardput
- Q462 (improvement): the fit note gives up the number it exists to carry: on the three 170 px boards the strip draws only the first word, so a page that lost 40 px says `B
- Q463 (improvement): the capture lease is enforced inside the HAL and unreachable from the app layer: `hb_hal_capture_acquire` (`hb_hal.h:190`, implemented at `hb_radio.c:
- Q464 (improvement): C15 claims an IR transmit the app cannot reach: `hb_claims.h:185` registers `X("C15", "IR TRANSMIT", HB_DEC_STUB, HB_EVID_NONE, HB_RB_NONE, 0, NULL, N
- Q465 (improvement): six interface functions are dead surface with no promise attached: `hb_hal_rescan` (`hb_hal.h:106`), `hb_hal_pin_reset` (`:206`), `hb_hal_pin_role_exi
- Q466 (improvement): the scene that is supposed to prove Q460 cannot fail: `06-terminal-typed` is in `sweep.sh:49` REQUIRED_SCENES and is driven by the knob `HB_TYPE=hello
- Q337 (improvement): the rule "no state change without a record" exists as a checker and the checker is in no gate, and at a7e2313 it is red on a correct tree: `python3 ho
- Q263 (improvement): Q259 is not fixed: the record exists and nothing reads it - reopened because its close carried no evidence; the claim above is from the pass that rais
- Q468 (improvement): every label whose visible-box flag is 0 must be named as cut, with its own box and the part that is visible, and a page that overflows must fail rathe
- Q469 (improvement): the shell's listing is taller than the body on the t-deck, independent of the record: `app_terminal.c:165-174` takes the body from `hb_app_body_for()`
- Q470 (improvement): the shell's output buffer is shared, so a listing concatenates onto the welcome line instead of replacing it: `out()` appends to the same buffer, and 
- Q471 (improvement): 730 cut labels across the sweep are content nobody can reach, and the record could not have said so before the reach field: every label now carries re
- Q222 (improvement): hb_web.c:297-344 streams the digest as it writes (mbedtls_sha256_update inside the receive loop, finish into proof.digest), so the record names the by
- Q230 (improvement): codes reports 35 codes and prints "the console has an arm for every chain code", which is the assertion that was missing - reopened under the rule tha
- Q235 (improvement): the layout report does not say which board it was rendered on, so a frame and its verdict cannot be attributed to a panel (claim rebuilt 2026-12-08 fr
- Q238 (improvement): the duplicate sweep:/clean: recipes are gone and the build log has no warnings - reopened under the rule that a read close needs a red path: closed by
- Q262 (improvement): no DBGSHED anywhere in the tree: the debug print shipped in the strip is gone - reopened under the rule that a read close needs a red path: closed by 
- Q331 (improvement): the writer lock refuses rather than parks, and the fork is constructible from the source - reopened under the rule that a read close needs a red path:
- Q339 (improvement): the row's overflow is gone and the shape that replaced it is stated: hb_scope.c:83-87 takes span_s as "not_after > now ? not_after - now : 0" so a sig
- Q472 (improvement): the log states no loss window and the page claims more than the writer can back: `hb_log.c:241` is `fflush(s_file)` inside `s_lock` and the file has n
- Q473 (improvement): a renderer that fails to start is reported as a renderer that lost its scenes, so the sentence an operator reads names the wrong cause: `sweep.sh:42` 
- Q478 (improvement): a refused token install is invisible on the panel the action was offered on: `install_cb` (app_mission.c:283) answers a failed install with `HB_LOGW` 
- Q479 (improvement): a result code with no sentence anywhere is reported as a pass: check_state_sentences prints `UNCOVERED: HB_ERR_CAP` as its last line and exits 0, and 
- Q481 (improvement): the inbox cap has no witness: the limits are in the tree (hb_web.c:191-192, `HB_INBOX_MAX_FILES 64u` and `HB_INBOX_MAX_BYTES (8u * 1024u * 1024u)`), a
- Q484 (improvement): an instrument's pass branch prints a sentence that reads as a failure: check_log_window.py:84 prints "app_logs.c: no persistence claim on the page" wh
- Q485 (improvement): the check that holds Q218 cannot see Q218's defect come back: check_scope_id.py excuses any write into s_scope.id inside the token install whenever th
- Q486 (improvement): the manifest cannot be verified with the tool everyone has: gen_manifest.py hashes docs/REGISTER.md but writes the bare name REGISTER.md into MANIFEST
- Q488 (improvement): check_readback_proof could not fail: it printed each set-then-read site and exited 0 unconditionally, so a config write with no read-back anywhere in 
- Q489 (improvement): check_guard_order could not fail either: it printed the bounds that sit after a function's first effect and exited 0, and on c9a7353 it printed 3 such
- Q491 (improvement): the reach field said "scroll" for 1526 cut draws at b9de460 and nothing on any of those frames tells the operator there is more below: no continuation
- Q493 (improvement): the sweep skips safe-s3 - it prints "skipped: safe-s3 - no panel size in the manifest" - so 48 of the tree's scene frames are rendered by nothing and 
- Q498 (improvement): check_timefmt.py reports a pass when it scans nothing: its --root defaults to ../.., so run from the tree root it walks no directory, prints "check_ti
- Q500 (improvement): 25 of the 50 checkers in host/tests and host/render derive their root from __file__ and never read QAREEN_ROOT, so the only way to run one against ano
- Q502 (improvement): layout-baseline.txt is the file whose whole job is to record what the sweep currently excuses, and its header was asserting a red that no longer exist
- Q503 (improvement): the device-compile gate's committed flag set is 174 absolute -I paths rooted at /downloads/hb, one machine's checkout, so on any other machine it comp
- Q504 (improvement): a header documented as generated that nothing generates, beside a colour that was deliberately changed and never recorded. components/qareen/src/ui/hb
- Q505 (improvement): a file that looks like evidence and is a copy of evidence, in a tree where nothing tells the two apart. The builder's snapshot commit d1d3758 committe
- Q506 (improvement): a render-side gate has a commit-then-verify shape that the drop recipe does not state. The sweep asks the build whether its binary is current (`make -
- Q507 (improvement): nothing in this tree reads a scrollbar, so the two screens that draw one wrongly and the two lines that fix them are both unmeasured. LVGL's AUTO draw
- Q509 (improvement): the field table under Q187 in findings.md was counted once and never re-counted, and it is wrong at c778903 in two places and silent in a third: it sa
- Q510 (improvement): the index line carries n and ms and nothing parses either: hb_evidence.c:905 is the only reader of an index line and it takes file and sha256 alone (s
- Q511 (improvement): offdevice is zero: nothing the device persists is read outside the firmware. A search of host/ for index.jsonl, chain.json and the metadata shape find
- Q513 (improvement): the set of checks a push runs excludes three entries - the sweep, the protected set and the device build - and only the sweep is actually skipped: pus
- Q514 (improvement): nothing refuses a generated header that has been committed to the tree: hb_build.h is generated into the build's output directory (item 6: ${CMAKE_CUR
- Q515 (improvement): a suite that cannot run is counted as a skip and a skip does not change the exit code: host/render/Makefile:155-188 increments skipped and sets rc onl
- Q516 (improvement): the render sweep can run zero frames and still be counted: host/render/Makefile:37 makes render depend on $(GEN_DIR)/hb_build.h and :84-85 declares th
- Q517 (improvement): the warn gate cannot compile the source item 6 added: host/render/Makefile:14 HOST_INCS carries no -I$(GEN_DIR), so the gate's compile of hb_bootline.
- Q187 (improvement): the record format's field inventory was written from the writers and not from the readers: the table under this row in findings.md lists what each of 
- Q527 (improvement): the header's axes band was sized for the string the page did not draw: page_budget() set `b.axes_rows = axes_rows_needed(s_axes_full)` (hb_ui.c:575) a
- Q528 (improvement): the layout record has two string writers and one of them cannot carry a symbol: collect_texts passes every byte above 0x1F through to the `texts` arra
- Q529 (improvement): the record's action budget and its action bar describe different objects, so every app frame reports `budget.actions` 0 beside a bar it lists cells fo
- Q530 (improvement): a result code with no sentence, and the gate that exists to catch it does not run in the test gate: hb_types.h:56 adds `HB_ERR_CAP = -16` and hb_resul
- Q533 (improvement): the logs page claims persistence and nothing on the device says what a power cut can lose: check_log_window is red at 3e543b2 with two lines - `hb_log
- Q534 (improvement): seven checkers are red at 3e543b2 and none of the seven is in the tests gate, so the gate set that runs on every test is a subset of the checkers that
- Q535 (improvement): the bar checker cannot fail on the thing it exists to protect, and its selftest is green on that: check_bar.py reads `bar` from every frame and fails 
- Q536 (improvement): the launcher's footer offers B BACK on a page the tree itself says has nothing to go back to, and the record cannot show it because the launcher's foo
- Q537 (improvement): the bar's fit measurement is wired to one app of twelve, and the terminal page's own bar fails it on both boards: hb_app_bar_check is declared at hb_a
- Q538 (improvement): hb_apps_ui.c:263-267 states a change it did not make: the comment reads "One line, never wrapped. This was LV_SIZE_CONTENT with ROW_WRAP", and the lin
- Q539 (improvement): the footer drops a cell with no note and no count: hb_toolkit.c:554 measures `bool tight = (total + 2 * pad) > w;` and :555 keeps the first cell and t
- Q540 (improvement): check_citations' closed-cited rule does not read the text it judges: `closed_but_cited = sorted(n for n in cited if n in closed)` (host/tests/check_ci
- Q542 (improvement): the only geometry checker passes every app page having checked nothing: 23 of the 24 frames on each board carry `rects` = [] - the launcher is the onl
- Q543 (improvement): the bar-cell reader was justified by a claim about a container that holds no back cell: hb_apps_ui.c:281-283 says "Item 10: the bar is the one contain
- Q544 (improvement): the width checker is tied to the shape of the defect rather than to the property, so the fix Q531 asks for cannot be verified by it: check_record_widt
- Q546 (improvement): the coverage baseline parks the two checkers the ruling said to fix rather than baseline, and parks them with reasons that say the checker is red: hos
- Q547 (improvement): the tree states two different things about whether the render sweep runs before a push: docs/GATES.md:26 lists it in the gate table ("| render sweep |
- Q549 (improvement): the scrollbar attribution hands a bar to the box that cannot explain it, and the app-settings failure on the 170x320 panels is the checker's, not the 
- Q553 (improvement): nothing on the board measures the image it booted: hb_boot_trust_eval() (hb_boottrust.c:18) now compares the manifest's image_hash with the digest a c
- Q557 (improvement): hb_log_init() resets some of its state and leaves s_open_failed, s_open_failures, s_file_bytes and s_file_lines stale, while the comment beside s_bloc
- Q558 (improvement): the refusal counter the mission page prints cannot count the refusals the gate's own record path creates: hb_gate.c:224-226 incremented s_refusals on 
- Q559 (improvement): hb_rsn.c:27-28 read one byte of the AKM suite and never the OUI, so any suite ending in 8 under another OUI was read as SAE and the network was classi
- Q560 (improvement): record_state() had no home for HB_ERR_CARD_READ, so a card read failure logged "state not identified by this build" for a code this build defines (hb_
- Q561 (improvement): hb_status_bar_refresh found the strip's right cluster with lv_obj_get_child(bar, 1) while every other function in hb_widgets.c finds it with strip_ite
- Q562 (improvement): the truncation flag hb_lay_add records was conditioned on the row having a value (`reserve && ...`), so a label cut on a value-less row was recorded a
- Q563 (improvement): the trace's span in hb_toolkit.c was computed in int8_t, so a range of 128 or more wrapped negative, was clamped to 1, and every value was drawn at th
- Q564 (improvement): app_nfc.c's only action could never succeed: hb_hal_nfc.c has no path that returns HB_OK, so POLL TAG always took the failure branch and said "no tag 
- Q565 (improvement): the launcher tile's badge was measured in a fixed 10 px face (hb_toolkit.c:798, hb_font_for_cell(10)) and drawn in the micro face, assigned again furt
- Q566 (improvement): the unlisted-artifact scan sat below the checkpoint ladder, so it was unreachable on every device this build can produce: with no chain.sig the functi
- Q567 (improvement): a captures directory that will not open, or opens and fails to enumerate, fell through to "N records, head matches" - the strongest verdict in the pro
- Q568 (improvement): on the device build the evidence key does not exist: hb_crypto.c:107-110 compiles find_evidence_key() to `return 0`, so hb_evidence_head_verify() answ
- Q569 (improvement): HB_AKM_ENTERPRISE has no producer: hb_detect.h:24 defines the enum, hb_detect.c:101 and :103 consume it, and hb_detect.c:589 hardcodes `fr.akm = HB_AK
- Q570 (improvement): on a cardless device the gate allows every gated effect: hb_gate.c:193-196 returns the decision unchanged for RECORD_NO_CARD ("no card is a state the 
- Q571 (improvement): the CC1101 on t-embed-cc1101 has no consumer. HB_DEV_CC1101 appears only as plumbing: the capability row (hb_caps.c:46), the board profile's name tabl
- Q572 (improvement): subghz requires a radio the flagship board does not have: the app is gated on HB_DEV_SX1262 (hb_caps.c:14), while t-embed-cc1101 lists HB_DEV_CC1101 a
- Q573 (improvement): a settings-store failure at boot leaves the device unlocked with one line of warning: qareen.c:59-66 sets a headline and a fault note and the boot fra
- Q575 (improvement): hb_app_t.summary is written sixteen times and read by nothing: no .c, .h, .py or checker outside build/ mentions the field except the declaration in h
- Q576 (improvement): C14 "NFC READ UID" was marked HB_DEC_BUILT - which hb_claims.h defines as the code path existing and doing its work - while hb_hal_nfc_poll() has no p
- Q577 (improvement): persistence was off by default and the PERSIST switch did not save its state, so the log kept only what fitted in RAM until someone pressed it, every 
- Q578 (improvement): the word "card" described storage that is not in the path: /storage is the FAT partition on the device's own flash, mounted once in boot_sequence(), a
- Q588 (improvement): three suites stub hb_gate_check_target() to ALLOW in order to be reachable at all - test_store_proofs.c:48, test_console_gate.c:64, test_case_begin.c:
- Q601 (improvement): the peripheral rail is raised before the panel driver is called and nothing in the tree has confirmed it comes up in time: hb_panel.c:120 drives pwr_e
- Q602 (improvement): the byte-for-byte drift check for the generated board table exists and goes red, and no push runs it: tools/boardgen.py --check compares hb_manifest_g
- Q603 (improvement): no inventory exists of which checks anything reaches, so a check can sit outside the gate path indefinitely and no report shows it: Q602 was one insta
- Q604 (improvement): the log-reserve probe printed its verdict on the Q272 hysteresis and asserted nothing about it: with the hysteresis dropped from the comparison in hb_
- Q605 (improvement): nothing checked whether a closed row's proof command reaches a script that can fail, so a row could be closed by a script whose every exit path is zer
- Q600 (improvement): the t-display-s3 manifest declares HB_INPUT_NONE, so the firmware believes the board has no control surface, and the vendor pin table says it has two 
- Q606 (improvement): the firmware has no driver for a two-button board, so the one board in the tree that has exactly two buttons cannot be operated: hb_input_kind_t (hb_b
- Q607 (improvement): no check asked whether a board can operate the controls it draws: the sweep renders every board whether or not its manifest declares an input, so 30 f
- Q610 (improvement): the mission screen's five-page split has no way to say which page a person is on, on the cardputer: that board is a compact panel, hb_app_panel drops 
- Q612 (improvement): the capability register's list is named as a scrolling page and no input in the tree can scroll it: screen_caps.c builds the claim rows with LV_OBJ_FL
- Q615 (improvement): the fast gate set is not deterministic: push.sh refused 3c73c13 with "make: *** [Makefile:231: tests] Error 1" and a tail of "make: *** wait: No child
- Q621 (improvement): nine fixture hooks are read in shipped product files with no HB_HOST_BUILD guard open at the site, so the branches are in the device image: src/ui/hb_
- Q636 (improvement): the input-paths gate reports 0 navigation events acted on some runs and 6 acted on the next with nothing changed. Seen twice tonight at the same commi
- Q638 (improvement): the hold gesture fires and what it calls does nothing. hb_input_indev.c times the press at HB_HOLD_MS 800 from the raw state and on completion calls h
- Q641 (improvement): the repaint check proves invalidation and rendering, not the firmware's flush. The host harness draws through its own flush callback (host/port/hb_hos
- Q642 (improvement): the PIN verification has no coverage from either harness. The host harness draws the lock through hb_lock_set_fake(true) and never executes hb_lock_ve
- Q643 (improvement): the case record is the one file in the evidence store written in place rather than through the temp+flush+fsync+rename+read-back path an artifact uses
- Q644 (improvement): every input-path row in the register is closed on a harness frame or a host suite, and none on a board: the lock took no input (Q635, closed), hold th
- Q645 (improvement): `ap on` brings up the device's access point and its web server. What it can destroy: nothing on the card - it is a network surface, not a write. What 
- Q646 (improvement): `trust replace <key id> <reason>` replaces the trusted signing key - the fingerprint the device accepts tokens from. What it can destroy: the trust an
- Q647 (improvement): `checkpoint <file in inbox/>` files a station-signed head for the open case. What it can destroy: nothing - it adds a record and writes no other state
- Q648 (improvement): `lock set <pin>` creates the credential every other console write, the lock screen and the PIN gate depend on. What it can destroy: nothing that exist
- Q649 (improvement): `lock clear <old pin>` removes the PIN, and with it the lock on every console write, the lock screen and the PIN gate. What it can destroy: the creden
- Q650 (improvement): the board the fit table calls `S3_supermini_madara` has a pin assignment that contradicts the module pinout it is built from, and nothing in either so
- Q651 (improvement): two private signing keys are committed and in history: host/tests/fixtures/evidence-signing.key.pem (RSA) and host/tests/fixtures/manifest-signing.key
- Q652 (improvement): the device has no evidence-signing key of its own: not found, and here is where I looked. components/qareen/src/core/hb_crypto.c:97-112 returns zero e
- Q655 (improvement): the mutation score for the token verifier is 29%, not a clean number: 60 sampled mutants of hb_token.c, 10 killed, 26 did not compile, 24 survived, so
- Q656 (improvement): `ap on` starts a Wi-Fi access point from the serial console and nothing on the row says what that exposes or what protects it: it is `console_write("a
- Q657 (improvement): `trust replace <key id> <reason>` replaces the trusted signing key, which is the anchor every evidence record is verified against: the key is read fro
- Q658 (improvement): `checkpoint <file in inbox/>` files a station-signed head for the open case: it cannot destroy a record, and its failure is the opposite - a head clai
- Q659 (improvement): `lock set <pin>` sets the device PIN through console_write_effect("lock-set", HB_EFFECT_LOCK_SET, ...) at hb_console.c:755, so it passes the gate, and
- Q660 (improvement): `lock clear <old pin>` destroys the only thing standing between a person at the lead and every gated write: it needs the old PIN (hb_console.c:761-765
- Q661 (improvement): C15's Needs line said no profile carries an IR transceiver while cardputer and t-embed-cc1101 both declare HB_DEV_IR in their manifests and hb_caps.c 
- Q662 (improvement): the host job in .github/workflows/gates.yml cannot pass: line 27 runs `make render && make warn && ... && make tests` and never runs `make vendor` or 
- Q663 (improvement): the mutation job is red on every run and leaves no record: `make mutation` is the whole job (gates.yml:68) and mutation-last-run.txt does not exist in
- Q664 (improvement): the published v0.4.1 release.json asset carries the literal `${GITHUB_REF_NAME}` as its version: the release workflow wrote it through a quoted heredo
- Q665 (improvement): the host token suites verify a 32-bit FNV-1a of the signed bytes where the signature goes (host/tests/test_scope_token.c:5 says so in its own header),
- Q666 (improvement): frames were cited as evidence without the axes the harness cannot reach: host/render/lv_conf.h draws 32-bit with a 2 MB pool while the device draws 16
- Q667 (improvement): checked and not a defect at b491089: the second review reports app_ble.c:110 showing an 'advertised services' section with no service UUID parsed anyw
- Q669 (improvement): the evidence write has two paths that return HB_ERR_ALREADY_RECORDED (`hb_evidence.c:862` and `:877`) when the content-addressed metadata names an art
- Q670 (improvement): absent pins are zero, not -1: boardgen emits only the fields a manifest declares and the generated table uses designated initialisers, so a pin a mani
- Q671 (improvement): the Wi-Fi page cannot join and cannot scan: there is no esp_wifi_connect anywhere in the tree (grep over components/ returns nothing), s_joined is set
- Q672 (improvement): the defence screen prints a measurement nothing measures: 'one sweep is 13 channels at a 400 ms dwell, 5.2 s per cycle, so a 1 s burst is heard on abo
- Q673 (improvement): the radio kill stops the ledger, not the radio: the body clears the lease slots, sets a flag and logs, and touches no driver. A control named kill has
- Q674 (improvement): the flasher names no board in the data it publishes: pages/manifest.json declares one build, one part and no board field, and pages.yml downloads that
- Q675 (improvement): the review that produced this footprint was not an instrument that could be checked: five of its thirteen findings named code or behaviour that is not
- Q676 (improvement): a green set of 50 could not see a suite that had not linked: nothing in GATES ran `make tests`, so the suite runner was a check no gate ran, and test_
- Q677 (improvement): a probe that reads another program's output can pass on the exact bug it was written to catch, and it happened twice in one day: hold_proof.sh took th
- Q678 (improvement): the controls cover 41 of the 81 check_*.py in host/tests, and 19 of them have neither a control nor a reason in the uncontrolled list, so nothing has 
- Q679 (improvement): two plants no longer planted, and each one ended the run instead of the control: break_typed_gate's plant stopped the harness compiling (obj/hb_input_
- Q682 (improvement): the gates workflow had no bound: twelve runs stuck in the cbmc job on one step ('every proof, as run.sh defines it') held runners for hours and nine m
- Q684 (improvement): check_readback_proof.py cannot go red on the defect Q373 closed. It fails only on a config write with no read-back in the same function; a proof that 
- Q704 (improvement): a press on an app page whose body held the ring did nothing on a keypad board, so a page opened at its top and the first press was silent: the body no
- Q705 (improvement): the first press on every app page of a rotary board was swallowed inside the toolkit and not in our code: lv_indev.c's encoder press path (the LV_KEY_
- Q706 (improvement): on the terminal page a press was silent on every board: the page builds its own container, so the press reached that container and not the page's firs
- Q724 (improvement): a hold is spent as the back gesture and its release is also delivered as a click on the focused object. On a page the back hides it; on the launcher t

### rule - 12 rows, class modification

- Q352 (modification): a refused token install is invisible on the screen that offers it: `app_mission.c:275-285` install_cb() tries `hb_scope_install_token_file()` on the i
- Q477 (modification): the device publishes eight events over four types into a bus that had no subscriber anywhere in the product, and two screens printed its counters as a
- Q494 (modification): the layout baseline says it can only shrink and nothing made it shrink: the T13 loop in check_layout.py read only labels that are still cut, so an ent
- Q499 (modification): three checkers in host/ report a pass having examined nothing, and a fourth passes over a hollow tree for a different reason. In a copy of b9de460 wit
- Q597 (modification): seven pages hide content below their own fold, and the mission page is the worst: on the 170x320 boards its body is 177 px and its content is 519, so 
- Q622 (modification): the serial input backend exists behind the input interface and is proved on the host; the two lists are the whole claim. PROVED ON HOST, by something 
- Q709 (modification): a checker that could not tell a refusal from an empty set: check_rostate asked every board for a frame, every board's render refused to answer, and it
- Q716 (modification): the gate runner answered nothing: `python3 host/tools/gates/run.py` printed no output at all and was killed at 110 seconds, so the one path that 56b95
- Q707 (modification): the sim's build refused a dirty tree at e508787e, but nothing checks a module that is already committed: a module can carry a -dirty stamp, or name a 
- Q720 (modification): negative_controls.py --part 2/2 exited 2 having printed nothing at all, so a refusing run reached its reader as an exit code with no reason - the wors
- Q726 (modification): the editing gate measures nothing: its own line reads "with the reset off terminal reads '0', so the check measures nothing", and it has been red in t
- Q727 (modification): an unknown command reaches no record: check_terminal_record prints "FAIL no refusal record was printed" on the tree as it stands, so the terminal's re

