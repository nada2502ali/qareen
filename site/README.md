# The install page

A single static page that flashes a Qareen board over WebSerial from a Chromium browser. It is
published by [`.github/workflows/pages.yml`](../.github/workflows/pages.yml) on a release tag, and
served from GitHub Pages.

```
site/
  index.html                       the page
  app.js                           board picker, manifest reader, artefact check
  style.css                        the firmware palette as CSS tokens
  boards.json                      the board table the page renders
  boards/<board>/manifest.json     ESP Web Tools manifest per board
  boards/<board>/qareen-factory.bin  fetched from the release at deploy, never committed
  stamp.py                         writes the release version into a manifest at deploy
```

## How it is built

It follows the standard for browser flashing rather than inventing one: ESP Web Tools, which
combines WebSerial with a manifest that describes the firmware, and picks the build for the
connected chip from that manifest. The page loads
`https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module` and uses
`<esp-web-install-button manifest="...">`, exactly as the project documents
(<https://esphome.github.io/esp-web-tools/>). The manifest schema is the documented one:

```json
{
  "name": "...", "version": "...",
  "new_install_prompt_erase": true,
  "builds": [
    { "chipFamily": "ESP32-S3", "parts": [ { "path": "qareen-factory.bin", "offset": 0 } ] }
  ]
}
```

The image has to be merged, not split: ESP-IDF produces bootloader, partition table and
application as separate files, and the page has no way to patch flash parameters per device, so
the `build` workflow merges them with `esptool merge_bin` into `qareen-factory.bin` and the page
writes that one file at offset `0x0`.

### What was learned from Bruce's installer

Bruce's page (<https://bruce.computer/flasher>, read 2026-12-10) is a SvelteKit app that loads a
vendored copy of the same ESP Web Tools component
(`/vendor/bruce-esp-web-tools/web/install-button.js?module`), offers a release selector, and
gives per-board download-mode instructions: the Cardputer needs G0 held while plugging in, the
T-Embed needs the encoder button held while pressing RST, the T-Deck needs the trackpad button
held while pressing RST. Its wiki (<https://wiki.bruce.computer/how-to-install/>) points at the
same page as the easiest install path.

Three things are taken from it: the per-board download-mode line next to the picker, because
that is where people get stuck; a version shown before the button, because "flash" with no
version is not a decision anyone can make; and the unsupported-browser message in the button's
own slots. One thing is deliberately not taken: Bruce ships one image per board, so its picker
selects a binary. Qareen compiles one board profile per build, so this picker selects a manifest
and tells the truth about the boards that have no image yet.

## What still blocks a board from being flashable here

Only the T-Embed CC1101 has a manifest, because it is the profile the firmware is built for
(`CONFIG_HB_BOARD_T_EMBED_CC1101`, the default in `main/Kconfig.projbuild`). The other five
profiles are in the firmware, and the page lists them as unsupported with the reason.

For a board to move to available, three things have to exist:

1. A build of that profile, produced by the `build` workflow with a matrix row for it, or by hand.
2. Its merged image attached to the release as `qareen-<board>-factory.bin`.
3. A manifest at `site/boards/<board>/manifest.json` naming that file, and a `status` of
   `available` in `site/boards.json`.

Then the deploy step has to fetch that asset next to the manifest. Today the workflow fetches one
asset, for one board; a per-board fetch is a loop over the available boards in `boards.json`.

## Adding a board

1. Add the row to `boards.json` with `id`, `name`, `panel`, `claims`, `profile`, `status`,
   `manifest`, and `download_mode`.
2. Add `boards/<id>/manifest.json` in the shape above, with the version the release will carry.
3. Add the board to the fetch step in `.github/workflows/pages.yml`.

## The version on the page

`site/stamp.py <manifest> <version>` writes the tag into the manifest at deploy, and refuses
anything that does not look like a version, so a manual run on a branch cannot stamp `main` into a
release page. The page reads the version back from the manifest it hands the installer, which is
why the number shown and the number written cannot drift apart.

## Running it locally

```bash
cd site && python3 -m http.server 8000
```

Open <http://localhost:8000>. WebSerial needs a secure context: `localhost` counts, a plain
HTTP address on the network does not, and on a plain HTTP page the button shows its
"not allowed" slot instead of a port picker.

Without a release asset beside the manifest the page says the file is not on the server and
skips nothing else, so a missing image is visible before a board is plugged in.

## One known supply-chain choice

The page loads ESP Web Tools from `unpkg.com`, pinned to major version 10, which is what the
project's own documentation shows. Bruce vendors its copy instead, which is the stronger choice
for a page that writes firmware to a device: a change at the CDN would reach this page without a
commit here. Vendoring is a follow-up, and it needs the built bundle committed under
`site/vendor/` with its licence.
