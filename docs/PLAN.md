# Step 3: plan

Status: written before implementation, reviewed in `docs/PLAN-REVIEW.md`, corrected in
`docs/DECISIONS.md`. Where the review changed something, the plan below is the corrected version.

## 1. What this phase ships

A single ESP32-S3 firmware, ESP-IDF v5.5, that boots into a real UI and behaves like a small
operating environment:

- boot sequence with a visible self test, then the launcher
- launcher: status bar, system gauges, mission scope state, application grid, dock
- application manager with manifests, permissions, lifecycle, crash accounting
- HAL boundary with runtime board detection and honest "no such hardware" answers
- ten working applications across the three pillars (offensive, defensive, hardening)
- HB shell (in-UI) plus a serial console for the same commands
- settings: permissions, reduced motion, storage, system info
- logging with a bounded ring buffer and optional persistence to storage
- two OTA application slots with rollback, version reporting
- a flashing guide that works from a clean machine

Not in this phase, and said so in the UI rather than faked: IR capture/transmit, NFC tag
polling, Sub-GHz capture, Pi 5 build, evidence chain of custody, plugin SDK, camera, CAN, GPS.

## 2. Targets and constraints

| Item | Value | Why |
|---|---|---|
| MCU | ESP32-S3, 16 MB flash, 8 MB octal PSRAM (N16R8) | LVGL + BLE + Wi-Fi in one image |
| Display | 800x480 RGB565 landscape | matches the deck's 7" panel; LVGL scales down later |
| Framework | ESP-IDF v5.5.6, CMake | component model, OTA, NVS, NimBLE |
| UI | LVGL 9.2 (vendored) | declarative widgets, animations, snapshot for tests |
| Radio | Wi-Fi STA + NimBLE observer | scans and passive monitoring only |
| Budget | app binary < 6 MB per OTA slot; LVGL internal RAM < 120 KB; boot to launcher < 3 s | leaves room for phase 2 |

## 3. Architecture

```
        apps/           manifests + screens (no driver calls, no direct LVGL beyond widgets)
          |
        ui/             design system, screens, display port
          |
        core/           app manager, permissions, scope, events, log, config, tasks, sys state
          |
        hal/            the only code that touches esp_* drivers
          |
        drivers         esp_wifi, nimble, i2c, spi, adc, rmt, fatfs
```

Dependency rule, enforced by review: `apps -> ui -> core -> hal`. Nothing calls upward. The UI
never calls `esp_*`. Applications never call `esp_*`. The HAL never calls the UI.

### Thread model

- **UI task** (`app_main`): owns LVGL exclusively. Runs `lv_timer_handler()` and the system tick.
- **Worker tasks**: scans and long I/O. They write into a mutex-protected snapshot and set a
  dirty flag; the UI task renders from that snapshot on its next tick.
- **Event bus**: one queue, one dispatch task, bounded at 32 events, dropped events counted and
  shown in Settings. Handlers may not touch LVGL; they set state and publish.
- **Radio callbacks** (promiscuous RX, NimBLE host): counters and copies into fixed buffers only.
  No allocation, no logging, no LVGL.

### Services

| Service | Responsibility | File |
|---|---|---|
| Application manager | registry, launch gate, state, crash count | `core/hb_app.c` |
| Permissions | bitmask declared per app, granted by operator, persisted | `core/hb_perm.c` |
| Scope | assessment id, CIDR allow-list, expiry, confirmation, denial counter | `core/hb_scope.c` |
| Events | bounded pub/sub bus with drop accounting | `core/hb_event.c` |
| Log | 160-entry ring, severity, optional persistence | `core/hb_log.c` |
| Config | NVS key/value with schema version | `core/hb_config.c` |
| Tasks | named worker with cancel and progress | `core/hb_task.c` |
| System state | one snapshot the UI reads (battery, temp, RAM, storage, uptime) | `core/hb_sys.c` |

## 4. Application model

Every application is a manifest plus hooks:

```c
typedef struct hb_app {
    const char *id, *name, *summary;
    hb_app_cat_t cat;        // OFFENSIVE / DEFENSIVE / HARDENING / LAB / SYSTEM
    uint32_t perms;          // declared, enforced before launch
    bool needs_scope;        // refuses to run without a confirmed assessment scope
    bool needs_confirm;      // refuses to run until the operator arms it
    const char *icon;
    hb_result_t (*start)(void);
    void (*stop)(void);
    void (*tick)(uint32_t dt_ms);
    lv_obj_t *(*view)(lv_obj_t *parent);
} hb_app_t;
```

Launch order: permissions -> scope -> confirmation -> `start()`. A confirmation covers exactly
one launch. Every denial is logged with the app id and the missing permission or scope.

### The three pillars, and how each is gated

- **Offensive** (Mission Center, Asset Recon): requires an active assessment with a parsed CIDR
  scope, an explicit confirm step, and a time limit. Out-of-scope targets are refused in the
  manager, counted, and logged. No scope means the app does not start at all, and the screen
  says why.
- **Defensive** (Defense Center, System Monitor): receive-only, no gating, always available.
  Rogue-AP and deauth anomaly counters come from passive frame observation, and the UI states
  that it sees only what its radio hears.
- **Hardening** (Settings, Permissions, Logs, Updates): always available, and the place where
  permissions are granted or revoked. Revoking a permission stops dependent applications.

## 5. HAL contract

One header, `hal/hb_hal.h`. Every call is allowed to answer `HB_ERR_NO_HW`. Nothing in the HAL
may invent a device, a reading, or a scan result.

Board detection at boot: probe the I2C bus, read chip-ID registers where a device answers,
probe the CC1101 version register over SPI, then pick a profile (`field-kit`, `nfc-kit`,
`rf-kit`, `core-s3`). An unrecognised module is reported as unknown, never guessed. An
unrecognised board runs `core-s3`: no transmit, no module assumed present.

## 6. UI

Design system in `ui/hb_theme.c` (palette from specification section 12.2, typography,
card/chip/header/dock styles) and `ui/hb_widgets.c` (line-art icon set, status bar, gauge,
card, dock). Screens compose widgets; no screen draws its own chrome.

Screens: boot, launcher, application page (header, workspace, action bar, activity panel),
settings. Motion: 170 ms fade plus 18 px slide on page change, launch scale on cards, and a
reduced-motion setting that drops durations to zero.

Icons are drawn from primitives (arcs, lines, rectangles) so the set stays consistent in stroke
weight and needs no image assets.

## 7. Storage

`/storage` FAT partition (4 MB) mounted at boot, with `logs/`, `cases/`, `exports/`. SD card is
an additional mount point when present. Log persistence is opt-in from Settings, buffered, and
flushed on a timer rather than per line.

## 8. Update and recovery

Two 6 MB OTA slots plus `otadata`. `esp_https_ota` fetches a signed-by-hash image, the new slot
is marked valid only after the UI reaches the launcher (`esp_ota_mark_app_valid_cancel_rollback`),
so a boot loop falls back to the previous slot. Version is reported in Settings and the status
bar.

## 9. Security model

- Applications declare permissions; the manager enforces them before `start()`.
- The terminal is itself an application with `SYS_ADMIN`; it cannot be launched without it, and
  every command it runs is logged. There is no hidden elevation path.
- Transmit is not compiled in for RF/NFC/IR in this phase. The defensive monitor is receive-only.
- Credential capture, AP impersonation, deauthentication injection and remote shells are absent
  from the codebase, not disabled by a flag.
- No simulated data path exists in the product. Where hardware is missing, the UI says so.

## 10. Milestones and acceptance

| # | Milestone | Acceptance test |
|---|---|---|
| M0 | repo, docs, build skeleton | `idf.py build` succeeds for esp32s3, binary produced |
| M1 | core services | host unit tests green: scope parse/expiry/gate, app gate matrix, log ring, config defaults |
| M2 | HAL + board detection | build with `-Wall -Wextra`; every HAL call returns `HB_ERR_NO_HW` rather than a fake value on a bare board |
| M3 | UI shell | five renders inspected: boot, launcher, app page, settings, permission denial |
| M4 | ten apps + HB shell | each app opens, states its hardware honestly, and a gated app refuses to launch without scope |
| M5 | storage + logging | logs persist to `/storage/logs` when enabled, survive reboot, bounded ring never grows |
| M6 | OTA + version | partition table has two slots, version shown, rollback path documented |
| M7 | flashing guide + push | a clean machine can flash from the guide; repo pushed private |

## 11. Verification

1. `idf.py build` with warnings enabled; zero warnings from our sources.
2. Host unit tests for the logic that decides whether something dangerous may run.
3. LVGL renders produced by compiling the same UI sources on the host and dumping the frame
   buffer to PNG; I inspect each render before it is reported.
4. Static checks: no `esp_` include under `ui/` or `apps/`; no `malloc` in a radio callback.
5. Honesty audit: every screen that could show hardware data has a "not present" branch.

## 12. Risks

| Risk | Mitigation |
|---|---|
| No physical board: everything is compile-verified, not run-verified | keep the honest "untested on hardware" list in README and report it every time |
| PSRAM/LVGL memory pressure | PSRAM framebuffers, LVGL pool in PSRAM, heap logged at boot, budget in section 2 |
| NimBLE + Wi-Fi coexistence | BLE initialised on demand, not at boot; measured heap; documented radio modes |
| Promiscuous monitor vs scan conflict | one radio mode at a time, shown in the UI |
| Binary size vs 6 MB slot | size check in the build; partition table adjusted if exceeded |
| LVGL 9 API churn | vendored at a pinned tag, no registry dependency |

## 13. Out of scope, stated in the UI

IR/NFC/Sub-GHz drivers, Pi 5 target, evidence chain of custody, plugin SDK, camera, CAN, GPS,
packet capture to pcap. Each appears in the app list as a screen that says what it does not do
yet, rather than as a working-looking placeholder.
