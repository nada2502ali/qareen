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


def keyboard_gap():
    """Boards that declare HB_DEV_KEYBOARD and carry no keyboard pin field with a value.

    D5: the manifests README had a section saying neither keyboard manifest has a single pin for it. cardputer.json
    carries kb_sel (3 rows) and kb_in (7 columns); t-deck.json carries kb_i2c_addr 0x55 and kb_int 46. A section that
    says the pins are missing while both manifests carry them is a document telling a reader the work is blocked on a
    document they already have.
    """
    out = []
    for p in sorted(MANIFESTS.glob("*.json")):
        try:
            d = json.loads(p.read_text(encoding="utf-8"))
        except (ValueError, OSError):
            continue
        if not isinstance(d, dict) or "HB_DEV_KEYBOARD" not in str(d.get("devices", "")):
            continue
        pins = False
        for key in ("kb_sel", "kb_in"):
            v = d.get(key)
            if isinstance(v, list) and v:
                pins = True
        for key in ("kb_i2c_addr", "kb_int"):
            v = d.get(key)
            if isinstance(v, int) and v >= 0:
                pins = True
        if not pins:
            out.append(p.stem)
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
        # D32: this read the cell's first two characters, so a bolded "**no**" passed while "no" failed - and the
        # column already bolds its other values ("**yes**, ..."). The emphasis is markup, not the answer, so the markup
        # comes off first and the answer is read whole.
        #
        # Three answers, because a build row can land before the first dispatch runs: "yes", a bare "no", and "not
        # yet" - and the last is only an answer when it says why. A bare "no" beside a build row is the D19 defect
        # (the image existed and the page said it did not); "not yet: the row landed today and no dispatch has run
        # since" is a fact a person can check, and refusing it would push the page towards a vaguer word.
        # D32: this read the answer by the shape of its first word, so "none", "no-image" and "n/a" all passed as
        # answers for a board with an image - and "no-image" is the plausible house style, which makes it the one a
        # person writes. The answer is read against a stated vocabulary now: three words, and the third one owes a
        # reason. A fourth word is a page nothing holds to anything, so it fails here rather than reading as fine.
        plain = re.sub(r"[*_`]", "", cell).strip().lower()
        answer = re.split(r"[,:]", plain)[0].strip()
        if answer not in ("yes", "no", "not yet"):
            fails += 1
            print("  FAIL %s's row in BOARD-IMAGES.md answers %r; this column has three answers - yes, no, and "
                  "\"not yet: <reason>\" - and a fourth is a word no check can read" % (board, cell))
        elif answer == "no":
            fails += 1
            print("  FAIL %s has a build row and BOARD-IMAGES.md says it has no image: %r" % (board, cell))
        elif answer.startswith("not yet") and ":" not in plain:
            fails += 1
            print("  FAIL %s says not yet and gives no reason, so nobody can tell a row that landed today from a "
                  "release that broke: %r" % (board, cell))

    text = MANIFEST_README.read_text(encoding="utf-8")
    # The sentence that names input kinds: every board it puts beside HB_INPUT_NONE must declare it.
    for line in text.splitlines():
        if "HB_INPUT_NONE" not in line:
            continue
        for board, kind in inputs.items():
            if board in line and kind != "HB_INPUT_NONE":
                fails += 1
                print("  FAIL the README puts %s beside HB_INPUT_NONE, and its manifest declares %s" % (board, kind))

    # D5: the keyboard section may exist only when a keyboard board really is missing its pins, and then it has to
    # name that board. A section about pins the manifests carry is a document that has outlived its subject.
    # D32: this keyed on the literal heading, so the same false section under another heading passed. What the rule is
    # about is the claim, not where it sits: a line that says a keyboard pin map is missing or absent, wherever it is.
    KEYBOARD_CLAIM = re.compile(r"pin\s+maps?[^\n]{0,60}\b(missing|absent)\b"
                                r"|\b(missing|absent)\b[^\n]{0,40}pin\s+maps?", re.I)
    if any(KEYBOARD_CLAIM.search(ln) for ln in text.splitlines()):
        gap = keyboard_gap()
        if not gap:
            fails += 1
            print("  FAIL the README says the keyboard pin maps are missing, and every keyboard manifest carries its "
                  "pins: %s" % ", ".join(sorted(p.stem for p in MANIFESTS.glob("*.json"))))
        else:
            for board in gap:
                if board not in text:
                    fails += 1
                    print("  FAIL %s declares HB_DEV_KEYBOARD with no pins and the README does not name it" % board)

    print("check_board_docs: %d built board(s), %d manifest(s), %d row(s) read, %d failed"
          % (len(built), len(inputs), len(rows), fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
