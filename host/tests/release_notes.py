#!/usr/bin/env python3
"""A release's notes, from a file in the tree.

The notes used to live in the build workflow's body - one body, published verbatim as every
release's notes - and release.json carried "notes": [] beside it, so the page printed "No
release notes are published for this version" while the release carried six. Notes are files
now: site/notes/<version>.md, one per release, and the release's own copy of them is whatever
that file says.

    python3 host/tests/release_notes.py 0.6.1   print the notes as a JSON list
    from release_notes import load          load("0.6.1") -> list[str] (empty when no file)
"""
import json
import pathlib
import sys

# The notes live with the site they are published on; this reader lives with the build tools.
NOTES = pathlib.Path(__file__).resolve().parents[2] / "site" / "notes"


def load(version, notes_dir=None):
    """The paragraphs of this version's notes, in order, or [] when it has no file."""
    directory = pathlib.Path(notes_dir) if notes_dir else NOTES
    path = directory / ("%s.md" % version)
    if not path.is_file():
        return []
    text = path.read_text(encoding="utf-8")
    paragraphs = [p.strip().replace("\n", " ") for p in text.split("\n\n")]
    return [p for p in paragraphs if p]


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: release_notes.py <version>")
    print(json.dumps(load(sys.argv[1]), indent=1))
