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
  release.json                     written at deploy from the release: version, commit, date, sizes, SHA-256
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
the button's own slots; and one board control that offers exactly the boards the release publishes an
image for.

Three things are done differently. The page confirms before it writes: a panel above the button
names the board, the version, the size of the image measured on the server, its published checksum,
the release date and the notes for that version, and says in plain words that writing erases the
board's settings and the card it holds. Nothing is selected for you: no board is chosen on load, the
write button stays disabled until one is, and changing the manufacturer clears the board and
disables the button again, so the page cannot write an image for a board the visitor is not looking
at. And no state of this page is a dead end: every row always has a real choice, the two empty
release buttons say they are empty rather than being silently missing, and when the image is not on
the server the notice says so and points at the by-hand path.

What is ours is the identity: the ghost, the sheet's three colours, the mono. The page carries one
row per board the release publishes an image for, from `boards.json`, and a picker that offers only
those rows: a board whose image is missing cannot be chosen because it is not `available`, and
`deploy_map.py` refuses to publish a row it has no image for. The board's own sentence about what it
cannot do is on the page before anything is clicked.

## One image per board, and a class per image

The partition table is compiled in, so an image is only valid for the flash size it was built for. The
board profile is compiled in too - panel, pins, which parts the board claims - so two boards of the
same flash size do not share an image either. An earlier pipeline built one image per class and named
it for the class, which meant one 16 MB file stood for whichever board the committed sdkconfig happened
to bind; that is why the names are per board now and the class is read from the image's own header.
docs/BOARD-IMAGES.md is the contract, and it names which boards need a build and which are a rename.

Each board has its own sdkconfig fragment (`sdkconfig.<board>`), and the fragment sets the flash size,
the partition table, the board symbol and nothing else.

A board appears in the picker only when the release carries an image built for it, and the deploy step
refuses a board with no image, or one whose image header names another class, rather than handing it
the nearest one. The 4 MB class has no board: safe-s3 is the image-fit measurement and never appears
in `boards.json`.

For a board to move to available, three things have to exist:

1. A merged factory image in the release, built for that board.
2. A manifest at `site/boards/<board>/manifest.json` naming that image.
3. A row in `site/boards.json` with `status: available`, `flash_mb` set, and a manifest path.

Then the deploy step has to put the image next to each manifest. Today the workflow fetches one
asset; a per-board fetch is a loop over the available boards in `boards.json`.

The reverse is refused: a `boards/<id>/manifest.json` that no row in `boards.json` names is not
published, because it is a page naming an image it does not have. Five of them shipped once - one
per board the firmware knows - and every one was a live manifest whose `qareen-factory.bin` answered
404. `site/deploy_map.py` refuses them before the upload and `host/tests/check_deploy_map.py` holds
the refusal with a case of its own. One image per board, and a row for every image.

## Adding a board

1. Add the row to `boards.json` with `id`, `maker`, `name`, `short`, `panel`, `claims`, `profile`,
   `status`, `manifest`, `download_mode`, `flash_mb` and, where the board has a fact of its own
   worth stating, `note_fact`. The line under the picker is derived from `flash_mb`; `note_fact` is
   only the board's own sentence.
2. Add `boards/<id>/manifest.json` in the shape above, with the version the release will carry.
3. Add the board to the fetch step in `.github/workflows/pages.yml`.

## What a release has to publish

The manifest can say the version, the chip family and the files. It cannot say when the release was
cut, what changed in it, or what the image's checksum is. Those live in `release.json`:

```json
{
  "version": "0.5.0",
  "tag": "v0.5.0",
  "commit": "8d64d0b58e740ea4ba574663ae03439fcae1740f",
  "date": "2026-12-18",
  "notes": ["one line per change", "written for a reader, not a changelog bot"],
  "files": { "t-embed-cc1101": { "bytes": 1870400, "sha256": "..." } }
}
```

It has one writer: the release job in `build.yml`, which writes it from the images it just built and
publishes it as an asset of the release it describes. The deploy fetches it, hashes the images it
downloaded against the rows in it, and copies it to `site/release.json` unchanged - it does not
write a second opinion. A release whose metadata disagrees with its own bytes (a version that is not
the tag, no commit, a board with no image, an image that hashes to something else) is refused by
name, with the fix in the message, and nothing is published.

The page reads it beside the manifest: `commit`, `date` and `notes` fill the confirmation panel, and
`files` gives the checksum for the file the installer will fetch. A value that is not published is
shown as `not published`, never left blank, and if `release.json` names a different version from the
manifest the page says so instead of quietly showing the wrong release's notes. `bytes` is not used
for the size on the page: that is measured with a HEAD request against the file the manifest names,
because the size of the thing on the server is the fact that matters.

`site/verify_live.py` is the same check from outside: it fetches the published site, follows the
manifest to the bytes, hashes them, and compares the result with the number the page prints. The
deploy runs it against the live URL after it publishes, and fails the run on a mismatch.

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

