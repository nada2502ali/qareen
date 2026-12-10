# The install page

A single static page that flashes a Qareen board over WebSerial from a Chromium browser. It is
published by [`.github/workflows/pages.yml`](../.github/workflows/pages.yml) on a release tag, and
served from GitHub Pages.

```
site/
  index.html                       the home page
  flasher.html                     the flasher
  nav.js                           the nav fold, shared by both pages
  app.js                           board picker, manifest reader, artefact check
  style.css                        the site palette as CSS tokens: the sheet's three colours
  assets/mark.png                  the ghost, one reduction of the delivered PNG
  assets/screens/*.png             six screens cropped from the redesign sheet, 356x696
  boards.json                      the board table the flasher renders
  boards/<board>/manifest.json     ESP Web Tools manifest per board
  boards/<board>/qareen-factory.bin  fetched from the release at deploy, never committed
  stamp.py                         writes the release version into a manifest at deploy
```

The root is the home page, not the installer: it carries the statement, the three blocks, the
screens and one call to action, and the flasher is `/flasher.html`. The screens on the home page are
crops of the redesign sheet's own device panels, not drawings made for the site.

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

The order is his: header, hero, instructions panel, release, manufacturer, board, install, footer,
and the nav folds to a button on a phone. Four things are taken from it: the per-board download-mode
lines, because that is where people get stuck; a version shown as a control before the button,
because "flash" with no version is not a decision anyone can make; the unsupported-browser message in
the button's own slots; and the manufacturer-then-board picker, so the list stays short as boards are
added.

Two things are done differently. This page says once, in plain words above the button, that flashing
erases the board's settings and the card it holds; his never tells the visitor before they commit.
And no state of this page is a dead end: every row always has a real choice, the two empty release
buttons say they are empty rather than being silently missing, and when the image is not on the
server the notice says so and points at the by-hand path.

What is ours is the identity: the ghost, the sheet's three colours, the mono. One 16 MB image serves
every 16 MB board, so four of the five board rows lead to the same bytes under four probes, and the
page says that in one line under the row instead of implying four different builds. The fifth row is
the safe profile, and its line says the screen stays off until the board is recognised.

## What still blocks a board from being flashable here

The partition table is compiled in, so what runs on a board is decided by its flash size, not by its
name. One 16 MB image serves every 16 MB board, and the board itself is picked at boot by probe, with
the safe profile as the fallback. That is why five rows in the picker lead to four byte-identical
images: the T-Embed CC1101, T-Embed, T-Deck and T-Display S3 are the same build under four probes,
and the fifth row is the safe profile, which draws nothing.

A board that is not a 16 MB ESP32-S3 cannot take the image. The Cardputer and the S3 supermini are
not in the picker for that reason, and the page says so where the profiles are listed rather than
offering a board that cannot boot.

For a board to move to available, three things have to exist:

1. A merged 16 MB factory image in the release, built once for the profile the firmware is
   configured for.
2. A manifest at `site/boards/<board>/manifest.json` naming that image.
3. A `status` of `available` for that row in `site/boards.json`.

Then the deploy step has to put the image next to each manifest. Today the workflow fetches one
asset; a per-board fetch is a loop over the available boards in `boards.json`.

## Adding a board

1. Add the row to `boards.json` with `id`, `name`, `panel`, `claims`, `profile`, `status`,
   `manifest`, `note` and `download_mode`. `note` is the line under the picker: it says what the
   chosen image is, and it is where a fallback has to say plainly what it does not do.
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
