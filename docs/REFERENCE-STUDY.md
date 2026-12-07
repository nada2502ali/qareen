# Step 1-2: reference firmware study

Read from source at `pr3y/Bruce` and `justcallmekoko/ESP32Marauder`, fetched 2026-12-07.
Nothing was copied. This document is what we learned and what we deliberately do differently.

## Licences first

| Project | Licence | What it means for us |
|---|---|---|
| Bruce | GNU **AGPL-3.0** | Strong copyleft plus the network clause. Reading and learning is fine. Copying any code, or writing files that are derived from its files, would force this repository to AGPL and would extend to anyone using the device over a network. **No code taken.** |
| ESP32 Marauder | **MIT** (Copyright 2020 Just Call Me Koko) | Reuse is permitted with the notice kept. We still reimplement on ESP-IDF; anything borrowed gets a notice and a line in `DECISIONS.md`. |

Both are Arduino/PlatformIO codebases; ours is ESP-IDF/CMake, so most patterns transfer as
ideas rather than as code.

## Bruce: shape and architecture

1,715 paths: `src/` 597, `lib/` 449, `boards/` 207, `sd_files/` 329.

- **Menu registry.** `src/core/main_menu.cpp` holds a `std::vector<MenuItemInterface*>` of
  module menus (`WifiMenu`, `BleMenu`, `RfMenu`, `IrMenu`, `RfidMenu`, `GpsMenu`, ...). Each menu
  is a class with `optionsMenu()` and a draw entry point. Adding a feature means adding a class
  and one line to that vector.
- **One display abstraction.** `src/core/display.cpp` sits over TFT_eSPI and owns drawing
  primitives: `drawMainBorder`, `loopOptions`, scrolling text, GIF playback, page-up/page-down
  tap zones for a grid menu. Every menu draws through it.
- **Config is a JSON document with the theme inside it.** `src/core/config.h` defines
  `BruceConfig : BruceTheme` persisted with ArduinoJson on SD/LittleFS. Colours are config, not
  constants.
- **Boards are pin tables plus build flags.** `boards/` has one entry per device; `lib/`
  vendors display drivers and sensor libraries.
- **Modules are compiled in, not installed.** `src/modules/<domain>` (wifi, ble, rf, ir, rfid,
  gps, nrf24, ethernet, lora, fm, pwnagotchi, badusb_ble, reverseShell) are gated by
  `LITE_VERSION`-style macros at build time.

What we take: the menu-as-registry idea, config owning the theme, per-board pin tables, and the
habit of keeping one display abstraction that every screen goes through.

What we do differently, and why:

- **Runtime manifests instead of a compile-time menu list.** Our applications carry a manifest
  (id, permissions, category, gating) and the manager enforces it. Bruce's menus are compiled in
  and each menu enforces its own rules, which is why permission logic is spread across menus.
- **ESP-IDF + LVGL, not Arduino + TFT_eSPI.** We need a real event loop, OTA slots, NVS and a
  component model, and the same core has to run on a Pi 5 later.
- **A design system, not per-screen drawing.** Palette, typography and chrome live in one theme
  module; screens compose widgets.
- **We exclude a class of features, not just hide them.** Bruce ships evil portal, karma attack,
  netcut, responder, socks4 proxy and a reverse shell. Our firmware has no code path that
  captures credentials, impersonates an AP, or disrupts a network. This is a product boundary,
  recorded in `DECISIONS.md`, not a menu toggle.

## ESP32 Marauder: shape and architecture

829 paths; `esp32_marauder/` is ~200 flat C++ classes driven by one Arduino sketch, with
`libraries/` vendored and a large board matrix.

- **Singletons with global reach.** `WiFiScan`, `MenuFunctions`, `Display`, `CommandLine`,
  `SDInterface`, `settings` are global objects used across the codebase.
- **A second surface: the CLI.** `CommandLine.cpp` implements a serial command interpreter in
  parallel with the menu, with its own help and argument parsing. Worth having: it is the
  debugging surface when the screen is the thing that is broken.
- **`DisplayLine` as a UI primitive.** Instead of laying out widgets, the UI is a scrolling list
  of lines with colours. Cheap, fast, and it is why Marauder can run on tiny panels.
- **Compile-time board guards.** `Display.h` uses `#error` to reject board/display
  mismatches, e.g. a CYD 3.5 target without `ST7796_DRIVER`. The build fails instead of the
  device booting into a wrong-panel state. We adopt this idea.
- **One giant scan class.** `WiFiScan` carries scanning, sniffing, channel control, pcap
  writing and attack modes. That is the shape we most want to avoid.

What we take: the compile-time mismatch guard, the idea of a second command surface next to the
GUI, and the reminder that a line-oriented view is sometimes the right UI.

What we do differently:

- **No global singletons.** Services are owned by `main`, handed out through headers, and the
  HAL is the only place that touches a driver. That is what makes a Pi 5 target possible later.
- **Board detection at runtime, with compile-time guards as a backstop.** Marauder knows its
  board because the build says so. We probe, identify by chip ID, and fall back to a safe
  default profile when identification fails, reporting the board as unknown instead of guessing.
- **No attack modes.** Same boundary as Bruce: no deauth injection, no beacon spam, no evil
  portal. The defensive monitor is receive-only and the offensive side is gated behind a scope.

## Feature comparison, and where we land

| Capability | Bruce | Marauder | Qareen |
|---|---|---|---|
| Launcher | icon grid or carousel | menu list | LVGL app grid, favourites, search |
| App model | compiled menu classes | compiled sketch | runtime manifest + manager + permissions |
| UI | TFT_eSPI drawing | line list | LVGL 9 with a design system |
| Config | JSON + theme | NVS/prefs | NVS with versioned schema, theme separate |
| Terminal | serial commands | serial CLI | HB shell app + serial console |
| Evidence | files on SD | pcap on SD/serial | case directory + hash chain (phase 2) |
| OTA | Arduino OTA / web | web installer | two OTA slots + rollback |
| Gating | per-menu | none | manager-level scope + confirmation |
| RF transmit | yes | yes | not compiled in this phase |

## What this means for our plan

Three findings shape the plan that follows:

1. The reference projects win by **breadth of drivers**, not by architecture. Our advantage has
   to be the platform layer: manifests, HAL, permissions, OTA, evidence. So the plan spends its
   first milestone on that layer, not on driver count.
2. **Compile-time board matrices rot.** Both projects carry hundreds of board definitions and
   still get panel mismatches. We keep a small supported-board list, detect at runtime, and fail
   loudly on mismatch.
3. **A second surface is not optional.** Both projects have a serial command path. We build the
   HB shell and the serial console in phase 1, because it is how the device gets debugged when
   the UI is the broken part.
