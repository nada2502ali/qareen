# Building this tree

## The host renderer: no board, no ESP-IDF

    make -C host/render render

That is the whole of it from a fresh clone. The command fetches the vendored mbedtls tree the first time,
because the renderer's crypto build needs its headers and `host/vendor/` is not tracked; after that it is
two `test -d` and nothing. It needs a C compiler, make, cmake, and network for that first fetch.

Measured from a clean worktree at `6221b329` with no `host/vendor`: sixty-nine seconds, `render` and
`render-crypto` both built, and `./render 01-launcher` writes a frame.

    make -C host/render sweep

draws every scene on every board whose manifest declares a panel, and compares the result against
`frames.sha256` in the run directory.

## The firmware: a board and ESP-IDF v5.5.6

The device build is the README's: `idf.py set-target esp32s3 build`, in the ESP-IDF container the release
workflow pins. It is not needed to build a renderer, run a suite or read a frame.

## What a missing vendored tree looked like

Until `6221b329` a fresh clone's first `make render` stopped with `mbedtls/pk.h: No such file or directory`
from `objc/hb_crypto.o`, because `render` builds `render-crypto` first (the sweep drives it) and the crypto
objects need the vendored headers. `vendor` is now an order-only prerequisite, so the fetch happens inside
the one command.
