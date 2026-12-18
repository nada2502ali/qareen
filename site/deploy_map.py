#!/usr/bin/env python3
"""Place each board's factory image beside its manifest, refusing a class mismatch.

The partition table is compiled into the image, so an image built for 16 MB flashed onto an 8 MB
board is a partition table naming space the chip does not have - and the two images differ by
sixteen bytes, which is not something a person reviewing a deploy will notice. So the mapping is
explicit: every board in site/boards.json declares its flash class, the release must carry an
image per class, and this refuses to publish a board whose class has no image.

    python3 site/deploy_map.py <assets-dir> <version>
"""
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent

# The ESP image header carries the flash size it was built for, in the high nibble of byte 3. That is
# a fact about the file rather than a claim in its name, so it is what the class check reads: a file
# called -8mb.bin that carries a 16 MB header is refused, not trusted.
FLASH_SIZE_MB = {0x0: 1, 0x1: 2, 0x2: 4, 0x3: 8, 0x4: 16, 0x5: 32, 0x6: 64, 0x7: 128}


def header_class(path):
    head = path.open("rb").read(4)
    if len(head) < 4 or head[0] != 0xE9:
        return None
    return FLASH_SIZE_MB.get(head[3] >> 4)


def main(argv):
    if len(argv) != 3:
        print("usage: deploy_map.py <assets-dir> <version>", file=sys.stderr)
        return 2
    assets, version = Path(argv[1]), argv[2]
    boards = json.loads((ROOT / "boards.json").read_text(encoding="utf-8"))["boards"]
    # One image per board. A manifest with no board behind it is a page that names an image it does not have: the tree
    # carried site/boards/<id>/manifest.json for every board the firmware knows while boards.json named one, so a
    # visitor who opened /boards/t-deck/manifest.json got a manifest whose qareen-factory.bin is a 404 - five boards
    # claiming an image that does not exist. A manifest directory boards.json does not name is refused here, before
    # anything is published, and the tree keeps one board per image it actually has.
    claimed = {str(Path(b["manifest"]).parent) for b in boards if b.get("manifest")}
    stray = sorted(p.name for p in (ROOT / "boards").iterdir()
                   if p.is_dir() and ("boards/" + p.name) not in claimed)
    if stray:
        for name in stray:
            print("::error::boards/%s/manifest.json has no board in boards.json and no image beside it"
                  % name, file=sys.stderr)
        print("deploy_map: refusing to publish %d manifest(s) that no board names - one board, one image"
              % len(stray), file=sys.stderr)
        return 1
    placed, missing = [], []
    for b in boards:
        if b.get("status") != "available":
            continue
        mb = b.get("flash_mb")
        if not mb:
            missing.append("%s: no flash class declared in boards.json" % b["id"])
            continue
        # The image is named for the board, not for the flash class: a class in the name let one 16 MB file
        # stand for whichever board the committed sdkconfig happened to bind. The class is still checked, one
        # line down, against the header the file carries.
        src = assets / ("qareen-factory-%s.bin" % b["id"])
        if not src.exists() or src.stat().st_size == 0:
            missing.append("%s: no image named for it (%s)" % (b["id"], src.name))
            continue
        got = header_class(src)
        if got != mb:
            missing.append("%s: %s carries a %s MB header, not %d MB - the image is for another class"
                           % (b["id"], src.name, got if got else "no", mb))
            continue
        dest = ROOT / b["manifest"]
        if not dest.exists():
            missing.append("%s: manifest %s is not in the tree" % (b["id"], b["manifest"]))
            continue
        man = json.loads(dest.read_text(encoding="utf-8"))
        if man.get("version") != version:
            man["version"] = version
            dest.write_text(json.dumps(man, indent=2) + "\n", encoding="utf-8")
        shutil.copyfile(src, dest.parent / "qareen-factory.bin")
        placed.append("%s <- %s (%d bytes, %d MB header)" % (b["id"], src.name, src.stat().st_size, mb))
    for line in placed:
        print("placed " + line)
    if missing:
        for line in missing:
            print("::error::" + line, file=sys.stderr)
        print("deploy_map: refusing to publish %d board(s) with no image for their own flash class"
              % len(missing), file=sys.stderr)
        return 1
    print("deploy_map: %d board(s) placed, every one with an image built for its own flash class" % len(placed))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
