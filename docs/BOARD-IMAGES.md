# One image per board: what the build matrix must produce

This is the contract between the site and CI. It exists because the flash class has been standing in for the board:
the release builds one image per class (4, 8, 16 MB) and names it for the class, so `qareen-factory-16mb.bin` is a
T-Embed CC1101 build only because `sdkconfig:603` happens to bind that symbol. Two boards now want 16 MB, and one
file cannot be two boards' image. Nothing below is optional and nothing below is a name two sides may each choose.

## Which boards, and which of them needs a build

| board | flash | fragment | image exists today? | what this change owes it |
|---|---|---|---|---|
| `t-embed-cc1101` | 16 MB | none (the default, `sdkconfig` binds it) | yes, `qareen-factory-16mb.bin` | a board-named copy of the file it already builds |
| `cardputer` | 8 MB | `sdkconfig.8mb` | **yes**, `qareen-factory-8mb.bin` since v0.4.0 | the same: the 8 MB class IS the Cardputer build, so this is a naming and copy problem, not a build problem |
| `t-embed` | 16 MB | `sdkconfig.t-embed` | yes, `qareen-factory-t-embed.bin` | nothing: the build row exists and the release serves it |
| `t-deck` | 16 MB | `sdkconfig.t-deck` | yes, `qareen-factory-t-deck.bin` | nothing: the build row exists and the release serves it |
| `t-display-s3` | 16 MB | `sdkconfig.t-display-s3` | **not yet**: the row landed 2026-12-22 and no dispatch has run since | a measured image, and a decision on whether a board with no control surface without a USB host is published as a device |
| `safe-s3` | 4 MB | `sdkconfig.4mb` | yes, `qareen-factory-4mb.bin` | nothing: it is the image-fit measurement, not a board, and it never appears in `boards.json` |

`t-display-s3` was left out of this table on purpose until 2026-12-22: it has no control surface without a USB host,
so it stays a manifest and a set of frames. Every board is built, so it has a row now, and the row is unmeasured -
whether the image is published as a device is still open.

## The matrix

One row per board, and the row is the board:

```yaml
matrix:
  include:
    - board: t-embed-cc1101   # extra: ""            -> sdkconfig (the committed default)
    - board: cardputer        # extra: sdkconfig.8mb
    - board: t-embed          # extra: sdkconfig.t-embed
    - board: t-deck           # extra: sdkconfig.t-deck
    - board: safe-s3          # extra: sdkconfig.4mb
```

Each row builds with `-D SDKCONFIG_DEFAULTS="sdkconfig;<extra>"` when `extra` is set, exactly as the two existing
fragments are applied today. A row with no `extra` builds the committed `sdkconfig`.

## The fragments

A fragment sets four things and nothing else. The board symbol is the one that decides the profile; the other three
are the flash part it will be written to, and a fragment that sets a symbol for a board whose partition table does not
fit that part is a brick with a plausible name.

| fragment | must contain |
|---|---|
| `sdkconfig.8mb` (exists) | `CONFIG_ESPTOOLPY_FLASHSIZE_8MB=y`, `CONFIG_ESPTOOLPY_FLASHSIZE="8MB"`, `CONFIG_PARTITION_TABLE_CUSTOM=y`, `CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions_8mb.csv"`, `CONFIG_HB_BOARD_CARDPUTER=y` |
| `sdkconfig.4mb` (exists) | the same four for 4 MB and `partitions_4mb.csv`, `CONFIG_HB_BOARD_SAFE_S3=y` |
| `sdkconfig.t-embed` (new) | 16 MB, `partitions.csv`, `CONFIG_HB_BOARD_T_EMBED=y` |
| `sdkconfig.t-deck` (new) | 16 MB, `partitions.csv`, `CONFIG_HB_BOARD_T_DECK=y` |

`CONFIG_HB_BOARD_<ID>` is the manifest id uppercased with `-` to `_`; `check_board_manifest.py` already fails if a
symbol and an id disagree, so a fragment with a typo in it is a red build rather than a firmware for the wrong panel.

## The asset names

Four files per row, and the board id is in every one of them:

```
qareen-factory-<board>.bin      merged image, offset 0, what the site serves
qareen-<board>.bin              OTA application image
bootloader-<board>.bin
partition-table-<board>.bin
```

The flash class moves out of the name and into the file's own header, where `deploy_map.py` already reads it (byte 3,
high nibble). A class in the name was how one 16 MB image came to stand for whichever board the committed sdkconfig
happened to bind.

## What must agree, key by key

`site/boards.json`, one entry per shipped board, and these fields are the ones the other files are read against:

| key | who reads it | must agree with |
|---|---|---|
| `id` | `deploy_map.py`, `app.js`, the release metadata step | the manifest's `id`, its file name, and `CONFIG_HB_BOARD_<ID>` |
| `flash_mb` | `deploy_map.py` (header check), the metadata step | the fragment's `CONFIG_ESPTOOLPY_FLASHSIZE`, and the header of `qareen-factory-<id>.bin` |
| `manifest` | `app.js`, `deploy_map.py`, `check_deploy_map.py` | `site/boards/<id>/manifest.json` must exist, and no directory may exist that `boards.json` does not name |
| `profile` | the page's board line | the Kconfig symbol the fragment selects |
| `status` | the metadata step and `deploy_map.py` | only `available` rows are published and only those need an image in the run |
| `note`, `claims`, `panel`, `download_mode` | the page, the person | the manifest's devices and panel size, and the vendor's flashing procedure |

`release.json`, written by the release job, and the page reads exactly these:

```json
{"version": "...", "tag": "v...", "commit": "<40 hex>", "date": "YYYY-MM-DD", "notes": [],
 "files": {"<board id>": {"bytes": 0, "sha256": "<64 hex>"}}}
```

`files` is keyed by board id and holds one entry per `available` row, computed from `qareen-factory-<id>.bin` in the
same run. The step must refuse, by name, a board with no image for its own flash class - it already does - and it must
now also refuse a board whose image header names a different class than `flash_mb`.

`site/boards/<id>/manifest.json` is the esp-web-tools manifest. Its `parts[].path` stays `qareen-factory.bin` because
`deploy_map.py` copies the board's image into that board's own directory under that name; the file it copies comes from
`qareen-factory-<id>.bin`. `version` is stamped by `deploy_map.py` from the tag and must equal `release.json.version`.

## What the page owes each board

The board's own sentence about what it cannot do, on the page, before anything is clicked:

- `t-embed-cc1101`: no battery reading yet - the gauge is declared and the driver is in the tree, unmeasured on the part.
- `cardputer`: no sub-GHz, NFC or IR app (the board has none of those parts in its manifest); 8 MB class, so the
  evidence volume is 1.9 MB.
- `t-embed`: no sub-GHz, NFC or IR app - this is the board without the radio.
- `t-deck`: the SX1262 answers and has no driver, so there is no Sub-GHz app; keyboard and trackball are the input.

And one sentence the page already carries and must keep: no image has run on real hardware.

## What this cannot be proven without

The device build (a toolchain and a container) and the release job (Actions). Everything in this document is a shape,
not a measurement: an image named for its board that has never been flashed is still a claim, and the page says so.
