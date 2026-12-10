# Curation: what we add, what we develop, what we leave out

Against the tree at `0731acd`. Every entry names the file and the function that
decides it, because "needs improvement" is not a finding.

Sources: file 20 (ecosystem map, 15 ideas), file 19 (MK SIGNAL code analysis),
and the code itself.

## 1. ADD

| Idea | Where it lands | What it unlocks |
| --- | --- | --- |
| 1. One firmware, many boards, board manifest | New `components/qareen/boards/manifests/*.json` read by `hb_hal_board.c`, consumed by `hb_caps.c` | A new handheld becomes a data file. `hb_caps_app_available()` already answers from a needs table with no compile-time switch, so the manifest only has to feed it |
| 3. Signed build manifest beside every binary | `hb_crypto.c` already has `hb_crypto_verify_manifest()` with **no caller**; wire it to a boot check and publish the manifest per release | The differentiator nobody in the class has: flags, versions and fuse state with provenance instead of a dump |
| 4. Per-board identity and touch calibration in settings | `hb_config.c` (keys already string based) plus a `board_profile_id` written at first boot | A settings file cannot silently mis-calibrate a different board. This is the one idea file 19 says to copy |
| 5. Background scanner task with a cached count | `app_wifi.c` and `app_ble.c` scan from the app's own tick today; move the scan into a task that publishes a cached result | The UI stops blocking on a scan, and the launcher can show a live count |
| 8. Device picker from the same manifest as CI | The flasher page and the build matrix both read the manifest | A port cannot exist in the docs and not in the build |
| 9. Wardriving to WiGLE CSV | New `app_wardrive.c` on the GPS and Wi-Fi HAL, writing through `hb_evidence_write()` | The most used defensive feature in the class, and it exercises the GPS family the matrix is missing |
| 12. Boot screen states board, version, build hash, secure-boot state | `screen_boot.c` (today it prints step status only) | Nobody in this class states its own security posture. A day of work, and it is a trust signal nobody has claimed |
| 13. Docs generated per board from the manifest | `docs/LAYOUT.md` and the build section generated from the same file | The device list becomes trustworthy instead of aspirational |
| 2. Merged single-image flashing per board | Release artefacts plus the existing flasher page | One click from a browser, no toolchain, and the bootloader still verifies the image |
| 14. A documented recovery path in the firmware | `docs/RECOVERY.md` exists; add a recovery mode and the button sequence to reach it | Every field bricking thread in this ecosystem ends in a third-party flasher. We can end ours in our own instructions |
| 15. One published scope list | `docs/CLAIMS.md` and `docs/FEATURE-MATRIX.md` merged into one page with the refusals in it | Bruce's checkbox list is why its scope is legible. Ours has to say what we will never do, not only what we do |

## 2. EXISTS BUT WEAK

**Evidence chain: a primitive with no caller.** `hb_chain.c:hb_chain_append()`
implements a hash chain correctly and `hb_chain_verify()` verifies it, but
nothing in the tree calls `hb_chain_append`. `app_mission.c:evidence_cb()` calls
`hb_evidence_write()`, which writes a file and a SHA-256 beside it. The records
are hashed, not chained, so the chain proves nothing about order or completeness.
Developing it means the evidence write appends to the chain before it returns and
the case view verifies the chain on open.

**Manifest verification: no caller.** `hb_crypto.c:hb_crypto_verify_manifest()`
and `find_manifest_key()` exist, and no code path calls either. A signature
check that nothing invokes is a claim with no evidence behind it. Developing it
means the boot path verifies the build manifest and the boot screen prints the
result.

**OTA: claimed in the README, absent from the code.** `README.md` line 30 says
"two slots, mark-valid + rollback; local-file update". There is no `esp_ota`
call, no partition switch and no rollback path anywhere in `components/qareen` or
`main`. This is the worst kind of defect in this register: a public claim that
the code does not support. Either the update path is built next, or the line
comes out of the README today. It should come out now and go back when the code
exists.

**Radio arbiter: not weak, and worth saying so.** `hb_radio.c` is a real arbiter,
not a launch check: a mutex, a named owner, a mode, a nesting depth so a matching
release cannot free a radio still in use, and a refusal counter with both owners
logged. `app_wifi.c`, `app_ble.c`, `app_defense.c`, `app_csi.c` and `app_nfc.c`
all acquire through it. The gap is coverage, not design: `app_subghz.c`,
`app_nfc.c` (for the poll, not the mode) and `app_ir.c` need auditing for paths
that touch hardware without acquiring.

**Console: four commands, no log format.** `hb_console.c` offers `help`, `info`,
`claims` and `run`. Every support conversation in this ecosystem starts with
"paste your serial log", and we have no designed log line: `HB_LOG*` is plain
text with no version, no boot id and no claim id. Developing it means one log
format with the build hash and the claim id in it.

**Capability layer: present, not yet manifest-driven.** `hb_caps.c` answers
`hb_caps_app_available()` from a static needs table keyed by app id, and
`hb_caps_has()` tests a device bitmask. That is already a data-driven answer with
no compile-time switch, which is the shape the board manifest needs. What is thin
is the source of the bitmask: it is set from a board profile struct, not from a
manifest, so adding a board still means touching code.

**Settings: one store, but no schema or version.** `hb_config.c` is a string-key
store over NVS with no schema version and no defined behaviour when a key is
missing beyond a caller-supplied default. File 19's warning about the DIV's
settings applies to us in a milder form.

## 3. SKIP

- **Accessory header (idea 6).** A hardware decision for the owner, not a
  firmware item; the plan can carry it as a board field and nothing more.
- **On-device WebUI (idea 7).** Adds an HTTP surface and an authentication
  problem to a device whose whole claim is that it does not take orders over the
  network. The console plus a signed export covers the text-heavy work.
- **App launcher partition (idea 10).** Multiple firmwares on one device means
  multiple owners of the radio and of the evidence store. It waits until the
  manifest and the arbiter are real.
- **The 48-tool list as a feature checklist.** Most of it is what we refuse. Using
  it as a to-do list would undo the refusal, which is the product.
- **Publishing a dump-derived build analysis.** File 20 is clear that the
  official binaries are published; a dump adds doubt, a signed manifest adds
  provenance.

## 4. The queue

Ordered by value over effort. Each line is the next thing to build.

1. Remove the OTA claim from the README. Minutes, and it is a false public claim.
2. Boot screen states board, version, build hash and secure-boot state. A day.
3. Board manifest, read by the HAL and the capability layer, with the three
   LilyGO boards moved into it first. This is the gate for everything else.
4. Manifest verification wired to boot, and the signed manifest published beside
   each binary.
5. Evidence chain: `hb_chain_append()` called from the evidence write, verified
   on case open.
6. Per-board identity and touch calibration in settings.
7. Background scan task with a cached result.
8. Docs generated per board from the manifest.
9. Wardriving to WiGLE CSV, on the GPS family.
   *Walked past, and serial went ahead of it (2026-12-10).* The planning directory has study, plan and review
   sets for items 10, 11, 12, 12B and 13 and none for this one, and the only two files in the tree that mention
   WiGLE are this list and `PLAN-MASTER.md`. A row the planning directory walked past is not the next row; it is a
   row that needs its own plan before it can be built. The serial input backend went ahead of it because serial
   improves a capability that already exists on every board, including the one with no input device at all, and
   because it is the prerequisite that makes USB and BLE testable, while item 9 is a new feature on a family the
   firmware does not ship. Item 9 is not dropped: it is unplanned, and it starts with a study.
10. Recovery mode and its button sequence.
11. One published scope list.
12. Merged per-board image and the browser flasher page.
