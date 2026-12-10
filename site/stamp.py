#!/usr/bin/env python3
"""Write a release version into a board manifest.

The install page shows the version it reads from the manifest the installer acts
on, so the number on the page has to be the number in the file. The deploy step
calls this with the tag it ran on, which is the only place the two can be made to
agree without a hand edit.

    python3 site/stamp.py site/boards/t-embed-cc1101/manifest.json 0.4.0
"""

import json
import sys


def main(argv):
    if len(argv) != 3:
        print("usage: stamp.py <manifest.json> <version>", file=sys.stderr)
        return 2
    path, version = argv[1], argv[2]
    if not version or version == "main":
        print("stamp.py: refusing to write %r as a version" % version, file=sys.stderr)
        return 2
    with open(path, encoding="utf-8") as fh:
        manifest = json.load(fh)
    manifest["version"] = version
    with open(path, "w", encoding="utf-8") as fh:
        json.dump(manifest, fh, indent=2)
        fh.write("\n")
    print("%s: version %s" % (path, version))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
