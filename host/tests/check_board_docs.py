#!/usr/bin/env python3
"""D19 and D9: two documents say what the tree does, and the tree says otherwise.

D19: BOARD-IMAGES.md's "image exists today?" column said no for t-embed and t-deck while .github/workflows/build.yml has
a row for both and the release serves both - a reader planning a flash was told two boards they can have do not exist.

D9: manifests/README.md said t-display-s3 and safe-s3 both declare HB_INPUT_NONE. t-display-s3 declares
HB_INPUT_SERIAL, and BOARD-TABLE.md agrees with the manifest.

Both are read against their source: the build matrix for the image column, the manifests for the input kinds. A board
with a build row must not be listed as having no image, and a board named beside HB_INPUT_NONE must declare it.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
BUILD = ROOT / ".github/workflows/build.yml"
IMAGES = ROOT / "docs/BOARD-IMAGES.md"
MANIFEST_README = ROOT / "components/qareen/boards/manifests/README.md"
MANIFESTS = ROOT / "components/qareen/boards/manifests"


def built_boards():
    text = BUILD.read_text(encoding="utf-8")
    return re.findall(r"^\s*-\s*board:\s*([a-z0-9-]+)\s*$", text, re.M)


def image_rows():
    """board -> the image cell of its row in BOARD-IMAGES.md."""
    rows = {}
    for line in IMAGES.read_text(encoding="utf-8").splitlines():
        if not line.startswith("| `"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 4:
            continue
        board = cells[0].strip("`")
        rows[board] = cells[3]
    return rows


def manifest_inputs():
    out = {}
    for p in sorted(MANIFESTS.glob("*.json")):
        try:
            d = json.loads(p.read_text(encoding="utf-8"))
        except (ValueError, OSError):
            continue
        if isinstance(d, dict) and isinstance(d.get("input"), str):
            out[p.stem] = d["input"]
    return out


def main():
    fails = 0
    built = built_boards()
    rows = image_rows()
    inputs = manifest_inputs()

    if not built or not rows or not inputs:
        print("check_board_docs: the build matrix, the image table or the manifests could not be read - nothing was "
              "compared, which is not a pass")
        return 1

    for board in built:
        cell = rows.get(board)
        if cell is None:
            fails += 1
            print("  FAIL %s has a build row and no row in BOARD-IMAGES.md" % board)
            continue
        if cell.lower().startswith("no"):
            fails += 1
            print("  FAIL %s has a build row and BOARD-IMAGES.md says it has no image: %r" % (board, cell))

    text = MANIFEST_README.read_text(encoding="utf-8")
    # The sentence that names input kinds: every board it puts beside HB_INPUT_NONE must declare it.
    for line in text.splitlines():
        if "HB_INPUT_NONE" not in line:
            continue
        for board, kind in inputs.items():
            if board in line and kind != "HB_INPUT_NONE":
                fails += 1
                print("  FAIL the README puts %s beside HB_INPUT_NONE, and its manifest declares %s" % (board, kind))

    print("check_board_docs: %d built board(s), %d manifest(s), %d row(s) read, %d failed"
          % (len(built), len(inputs), len(rows), fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
