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
  assets/mark.png                  the small ghost, the nav mark, one reduction of the delivered PNG
  assets/icon-180.png              the tab icon, the same mark on the sheet's ground
  assets/banner.png                the owner's delivered banner; the hero on both pages
  boards.json                      the board table the flasher renders
  release.json                     the release's own metadata: date, notes, file sizes, SHA-256
  boards/<board>/manifest.json     ESP Web Tools manifest per board
  boards/<board>/qareen-factory.bin  fetched from the release at deploy, never committed
  stamp.py                         writes the release version into a manifest at deploy
```

The root is the home page, not the installer: it carries the statement, the three blocks and one
call to action, and the flasher is `/flasher.html`. Both pages open with the banner, which carries
its own wordmark, so no second lockup is set beside it; the nav keeps the small ghost alone as the
mark, and the line under the banner on the home page says it is a design render that has not run on
hardware. `site/assets/banner.png` is the same file as the repository's `assets/banner.png`: the
site is published as its own root, so it needs its own copy, and the `cmp` in `APPLY.md` keeps the
two honest.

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

Three things are done differently. The page confirms before it writes: a panel above the button
names the board, the version, the size of the image measured on the server, its published checksum,
the release date and the notes for that version, and says in plain words that writing erases the
board's settings and the card it holds. Nothing is selected for you: no board is chosen on load, the
write button stays disabled until one is, and changing the manufacturer clears the board and
disables the button again, so the page cannot write an image for a board the visitor is not looking
at. And no state of this page is a dead end: every row always has a real choice, the two empty
release buttons say they are empty rather than being silently missing, and when the image is not on
the server the notice says so and points at the by-hand path.

What is ours is the identity: the ghost, the sheet's three colours, the mono. The line under the
board row is not written for any one board: it counts the boards in the chosen board's flash class
from `boards.json`, so the four 16 MB rows say that one image serves this board and the other three
in the class, naming them, and a class of one says that the board takes an image of its own. A
board's own sentence is appended from its `note_fact` entry.

## Flash classes, not board names

The partition table is compiled in, so what runs on a board is decided by its flash size, not by its
name. One 16 MB image serves every 16 MB board, and the board itself is picked at boot by probe, with
the safe profile as the fallback.

Six boards are in the picker, in three classes: the T-Embed CC1101, T-Embed, T-Deck and T-Display S3
are the same 16 MB build under four probes; the M5Stack Cardputer takes an 8 MB image, whose
partition table has no storage volume, so the evidence record cannot be written to a card on it; and
the generic ESP32-S3 row is the 4 MB safe profile, which draws nothing on screen by design.

A board that is not in one of those classes cannot take an image. A board appears in the picker only
when the release carries an image built for its own flash class; the deploy step refuses a board
whose class has no image rather than handing it the nearest one.

For a board to move to available, three things have to exist:

1. A merged factory image in the release, built for the board's own flash class.
2. A manifest at `site/boards/<board>/manifest.json` naming that image.
3. A row in `site/boards.json` with `status: available`, `flash_mb` set, and a manifest path.

Then the deploy step has to put the image next to each manifest. Today the workflow fetches one
asset; a per-board fetch is a loop over the available boards in `boards.json`.

## Adding a board

1. Add the row to `boards.json` with `id`, `maker`, `name`, `short`, `panel`, `claims`, `profile`,
   `status`, `manifest`, `download_mode`, `flash_mb` and, where the board has a fact of its own
   worth stating, `note_fact`. The line under the picker is derived from `flash_mb`; `note_fact` is
   only the board's own sentence.
2. Add `boards/<id>/manifest.json` in the shape above, with the version the release will carry.
3. Add the board to the fetch step in `.github/workflows/pages.yml`.

## What a release has to publish

The manifest can say the version, the chip family and the files. It cannot say when the release was
cut, what changed in it, or what the image's checksum is. Those live in `site/release.json`:

```json
{
  "version": "0.4.0",
  "date": "2026-12-10",
  "notes": ["one line per change", "written for a reader, not a changelog bot"],
  "files": { "qareen-factory.bin": { "bytes": 1738880, "sha256": "..." } }
}
```

The page reads it beside the manifest: `date` and `notes` fill the confirmation panel, and `files`
gives the checksum for the file the installer will fetch. A value that is not published is shown as
`not published`, never left blank, and if `release.json` names a different version from the manifest
the page says so instead of quietly showing the wrong release's notes. `bytes` is not used for the
size on the page: that is measured with a HEAD request against the file the manifest names, because
the size of the thing on the server is the fact that matters.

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

## The simulator's modules

`sim.html` and `sim.js` drive five WebAssembly modules, one per board, in `site/sim/`. Each module is a
build of this firmware: the harness that draws every frame the gates check, plus `sim/qareen_sim.c`, which
is the entry point the page calls. `sim/build.sh` produces them, and it takes its source and include lists
from `host/render/Makefile` rather than keeping a second copy of them.

Two things are true of this set and were not true of the set it replaced:

- **It is reproducible.** `./sim/build.sh` builds all five from the checked-out tree. The set that was
  published before this one was built by a script that exists nowhere in the tree or in its history, and
  the entry point that defined the ten exports the page calls was not in the tree either, so those files
  could not be rebuilt and carried no commit id.
- **It names its tree.** Every module carries the commit it was built from, and answers with it:
  `m.UTF8ToString(m._qareen_build())` returns `8334faec720e`, or the same with `-dirty` appended when the
  working tree had uncommitted changes. A module that cannot name the tree it came from cannot be checked
  against anything.

The new modules do not reproduce the shipped ones byte for byte, and they are not meant to: the shipped
set is unverifiable, this set is reproducible from the commit named above. Re-cut the published bundle from
this set, not from the old files.
