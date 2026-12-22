#!/usr/bin/env python3
"""A20: an entry the walk cannot read is still an entry, and the page says so.

The defect: app_files' walk dropped an entry whose path did not fit or whose stat failed before it counted it, so
"N of M shown" counted the entries the page had managed to read and called that the folder - and a folder whose
every entry failed stat drew "This folder is empty." over a card with files on it.

The instrument is the frame the app draws. The harness's files fixture (HB_FILES_UNREADABLE=1) puts one dangling
symlink among its 25 readable files: readdir hands it over, stat refuses it. The page must count it and say one
entry could not be read. The same render without the knob is the other direction - the sentence must not appear
on a folder whose entries all read - so a page that always prints it fails here too.
"""
import json
import os
import pathlib
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
RENDER = HERE.parent / "render" / "render"


def texts(env_extra):
    out = tempfile.mkdtemp(prefix="hb-a20-")
    env = dict(os.environ)
    env["HB_OUT_DIR"] = out
    env["HB_ALLOW_DIRTY"] = "1"
    env.update(env_extra)
    argv = [str(RENDER), "app", "files"]
    r = subprocess.run(argv, capture_output=True, text=True, timeout=300, env=env)
    if r.returncode != 0:
        raise SystemExit("check_files_unreadable: %s exited %d: %s" %
                         (" ".join(argv), r.returncode, (r.stderr or r.stdout).strip()[:300]))
    lay = pathlib.Path(out) / "app-files.layout"
    if not lay.exists():
        raise SystemExit("check_files_unreadable: %s wrote no layout" % " ".join(argv))
    d = json.loads(lay.read_text(encoding="utf-8"))
    return [t.get("t", "") for t in d.get("texts", []) if isinstance(t, dict)]


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    plain = texts({})
    unread = texts({"HB_FILES_UNREADABLE": "1"})

    check("the readable fixture draws the count row it drew before",
          any(t == "14 of 25 shown" for t in plain), "strings: %r" % plain[:0] or "count row missing")
    check("a folder whose entries all read says nothing about unreadable entries",
          not any("could not be read" in t for t in plain))
    check("the unreadable entry is counted in the folder's total",
          any(t == "14 of 26 shown" for t in unread),
          "found %r" % [t for t in unread if "shown" in t])
    check("the page says one entry could not be read",
          any(t == "One entry could not be read." for t in unread),
          "found %r" % [t for t in unread if "read" in t])
    check("a folder with unreadable entries is not called empty",
          not any("empty" in t.lower() for t in unread))

    print("check_files_unreadable: 5 properties read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
