# File 15 walked against this tree

22 capabilities, each with the way it already failed somewhere in the wild and the
design change that prevents it here. Status is one of: **protected** (the design
already prevents it), **change needed** (a concrete gap, listed), **cannot
protect** (a real limit that must be said on screen).

## Radio and wireless

| Capability | Status | Why, in this tree |
| --- | --- | --- |
| Beacon and SSID injection | cannot protect | No raw transmit path exists and none may be added for our refused features. Where a transmit path does exist, the rule is to assert the effect: read the frame back and compare bytes, never report "done" for calling an API (D43). |
| Deauthentication as a feature | protected | Not built, refused under file 11 and recorded in hb_hal_wifi.c as a design refusal. |
| BLE advertisement flood | protected | Not built. Any future BLE transmit is bounded, single-shot and rate-limited, and must assert the advertisement appeared. |
| BLE bonding and pairing state | change needed | Radio re-init has no state-restoration checklist yet; add one and a pair-reinit-reconnect test when the BLE driver lands. |
| Passive Wi-Fi monitoring (CSI) | change needed | Every monitor needs a liveness signal measured at the radio, not the feature's own counter. The Defense Center shows frames seen from the radio; the CSI monitor is not built yet and must carry the same signal. |
| Sub-GHz receive and decode | change needed | Buffer must be sized from the longest protocol claimed, with truncation reported as an error. Current Sub-GHz HAL has no capture buffer sizing yet. |
| Sub-GHz transmit | protected | No transmit call in the HAL at all, so nothing can substitute a buffer. When it lands it takes an immutable frame handle (D40). |
| NFC parsing of untrusted tags | change needed | Parser contract and fuzz corpus are specified (D39) but the hardened loader is not written; until it is, NFC stays read-UID only. |
| NFC file loading | change needed | Same loader gap. Any file that can arrive from another person is untrusted input. |
| NFC card emulation | protected | Not built; deferred, and when built it must state per-card-type timing and known rejecting readers. |
| Radio arbitration across modules | protected | One owner per radio via hb_hal_radio_acquire, modules probed at boot with the result shown, and a board whose radio cannot be reached fails its self-test instead of shipping a dead menu item (D34, D51). |
| Shared 2.4 GHz module | protected | The status bar now names whichever of Wi-Fi or BLE holds the radio, and no screen implies both are covered continuously. |

## Platform

| Capability | Status | Why, in this tree |
| --- | --- | --- |
| Firmware update from local storage | change needed | Manifest and verifier exist (D35); the update path that refuses unsigned images and writes only the inactive slot is not written yet. |
| Capture and config persistence | change needed | Atomic write rule is decided (D52) but config still writes in place; needs temp, fsync, rename, previous version kept. |
| Filesystem correctness on removable media | change needed | Every capture must be read back and hash-compared after write; not implemented. |
| Timestamps on evidence | protected | Evidence timestamps come from the clock plus an explicit time_source field, never the filesystem, and carry an anchor slot that only RFC 3161 can fill. Unanchored records are not described as timestamped. |
| Memory budgets on normal flows | change needed | No per-feature heap budget or high-water reporting yet; the named crash sequence (open Sub-GHz, read, pick RAW, send) is the test to run once transmit exists. |
| Web or network management interface | protected | Off by default, no interface in the build, per-device secret required before one can be enabled (D44). |
| Default credentials | protected | No default credentials exist in the build. |
| Device lock (PIN) | change needed | A PIN lock is implemented and its claim is the glass, not the flash: `hb_lock.c` keeps a salted SHA-256 of the PIN in NVS, `hb_lock_verify()` counts tries and waits out a doubling lockout, and the boot path opens on the lock screen when a PIN is set (`hb_ui.c:1231`). Changing the PIN needs the old one (`lock clear <pin>`, then `lock set <new pin>`). The try count, the lockout round and the wait left are in NVS (Q315), so a power cycle repeats the penalty instead of erasing it. What is still missing: a way to set a PIN from the UI, because the SET PIN screen has no caller, so a PIN is set from the console. |
| Wide board matrix | protected | Short board list, capability detection, boot self-test, and a board is not listed as supported until its drivers run (D34, D50). |
| Unsigned or unvalidated flashing | change needed | The manifest verifier exists but the flashing flow does not call it yet; docs/FLASHING.md must state the recovery path per board. |
| Allocation and GUI primitives | change needed | No allocator wrappers of our own, and the GUI text path is not yet in a fuzz corpus. |
| Plugin or extension surface | protected | No plugin surface exists in v1; plugins are processes when they arrive (D38). |
| Service contracts between modules | change needed | Contracts are not tested from the caller's side including teardown; add those tests with the input drivers. |

Count: 8 protected, 13 change needed, 1 cannot protect. The single "cannot
protect" is honest: we refuse those transmit features, so there is nothing to
protect, and the UI must never imply otherwise.
