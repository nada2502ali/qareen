#!/usr/bin/env python3
"""Check a published site the way a stranger with a board would.

The deploy verifies the artifact it uploaded. This checks the thing a person actually gets: the live
URL, the release metadata it serves, the manifest that metadata is supposed to describe, the bytes the
manifest names, and the hash of those bytes against the number the page will print. Nothing here reads
the tree; every fact comes over HTTP, which is the only path a visitor has.

It answers four questions, and prints the answer to each rather than a verdict alone:

  - does the release metadata name a version that is a version, and a commit that is a revision?
  - does it describe exactly the boards boards.json offers, and no others?
  - does the file each manifest names hash to the number the page will show, at the size it claims?
  - does the installer have what it needs: one ESP32-S3 build, a part at offset 0?

    verify_live.py --base https://example.github.io/qareen/ [--expect-version 0.5.0]
                   [--retries 12] [--delay 10]

Exit status is 0 only when every board passes. A retry loop is for GitHub Pages, which serves a new
deployment a minute or so after the upload returns.
"""
import argparse
import hashlib
import json
import re
import sys
import time
import urllib.error
import urllib.request

VERSION = re.compile(r"\d+\.\d+\.\d+([.-][0-9A-Za-z.-]+)?\Z")
COMMIT = re.compile(r"[0-9a-f]{40}\Z")


def get(url, tries=1, delay=0):
    last = None
    for i in range(tries):
        try:
            req = urllib.request.Request(url, headers={"Cache-Control": "no-cache"})
            with urllib.request.urlopen(req, timeout=120) as r:
                return r.read()
        except (urllib.error.URLError, urllib.error.HTTPError, TimeoutError) as e:
            last = e
            if i + 1 < tries:
                time.sleep(delay)
    raise SystemExit("verify_live: %s is not answering (%s)" % (url, last))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", required=True, help="the site's root URL")
    ap.add_argument("--expect-version", default=None,
                    help="the version this deploy was supposed to publish")
    ap.add_argument("--retries", type=int, default=1,
                    help="attempts before a mismatch is called a mismatch (Pages serves a new deploy late)")
    ap.add_argument("--delay", type=float, default=10.0)
    args = ap.parse_args()
    base = args.base if args.base.endswith("/") else args.base + "/"

    fails, lines = [], []

    def check(ok, line):
        (lines if ok else fails).append(line)
        return ok

    try:
        rel = json.loads(get(base + "release.json", args.retries, args.delay))
    except SystemExit:
        raise
    except ValueError as e:
        print("verify_live: release.json is not JSON (%s)" % e)
        return 1

    ver = rel.get("version")
    commit = rel.get("commit")
    check(isinstance(ver, str) and bool(VERSION.match(ver)),
          "version %r is a version" % (ver,))
    check(isinstance(commit, str) and bool(COMMIT.match(commit)),
          "built from commit %s" % (commit,))
    if args.expect_version:
        check(ver == args.expect_version,
              "version is %r, this deploy published %r" % (ver, args.expect_version))

    boards = json.loads(get(base + "boards.json", args.retries, args.delay)).get("boards") or []
    available = [b for b in boards if b.get("status") == "available"]
    files = rel.get("files") or {}
    check(set(files) == {b["id"] for b in available},
          "the metadata names %s and boards.json offers %s"
          % (sorted(files), sorted(b["id"] for b in available)))

    for b in available:
        bid = b["id"]
        row = files.get(bid) or {}
        try:
            manifest = json.loads(get(base + b["manifest"], args.retries, args.delay))
        except ValueError as e:
            fails.append("%s: manifest is not JSON (%s)" % (bid, e))
            continue
        builds = manifest.get("builds") or []
        build = builds[0] if builds else {}
        parts = build.get("parts") or []
        check(len(builds) == 1 and build.get("chipFamily") == "ESP32-S3",
              "%s: the installer builds for %s" % (bid, build.get("chipFamily")))
        check(bool(parts) and all(int(p.get("offset", -1)) >= 0 for p in parts),
              "%s: %d part(s), the first at offset 0x%x"
              % (bid, len(parts), int(parts[0].get("offset", 0)) if parts else 0))
        check(parts and int(parts[0].get("offset", -1)) == 0,
              "%s: the merged image is written at offset 0" % bid)
        check(manifest.get("version") == ver,
              "%s: the manifest offers version %r, the metadata %r"
              % (bid, manifest.get("version"), ver))
        if not parts:
            fails.append("%s: the manifest names no file, so there is nothing to hash" % bid)
            continue
        url = base + b["manifest"].rsplit("/", 1)[0] + "/" + parts[0]["path"]
        body = get(url, args.retries, args.delay)
        got = hashlib.sha256(body).hexdigest()
        check(len(body) == row.get("bytes"),
              "%s: %s is %d bytes, the page will print %s" % (bid, parts[0]["path"], len(body), row.get("bytes")))
        check(got == row.get("sha256"),
              "%s: %s hashes to %s, the page will print %s" % (bid, parts[0]["path"], got, row.get("sha256")))
        print("site: %s %d bytes sha256 %s version %s commit %s"
              % (bid, len(body), got, ver, commit))

    for line in lines:
        print("ok   " + line)
    if fails:
        for line in fails:
            print("FAIL " + line)
        print("verify_live: %d check(s) failed against %s" % (len(fails), base))
        return 1
    print("verify_live: %s is consistent - every number the page prints is the file it serves" % base)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
