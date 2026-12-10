#!/usr/bin/env python3
"""Fail when a protected name appears in the tree.

Q447: two names reached the tree - one in a test fixture, one in the licence holder - and neither is a
defect in the product, so no other gate could see them. This one holds sha256 digests of the forbidden
strings, normalised by lowercasing and collapsing whitespace, and scans every text file for candidate runs
of one to three words, hashing each and comparing. It says only that a protected name appeared and where,
never which one.

The empty-set rule applies here as everywhere else: an empty digest file, or a scan that found no text to
read, fails. A name gate that passes by finding nothing is the joke it exists to prevent.
"""
import hashlib
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
DIGESTS = HERE / "protected-names.txt"
SKIP_DIRS = {".git", "lvgl", "vendor", "__pycache__", "build", "managed_components", "node_modules"}
SKIP_EXT = {".png", ".ppm", ".jpg", ".jpeg", ".gif", ".pdf", ".o", ".a", ".bin", ".tar", ".gz", ".zip", ".ico", ".woff", ".woff2"}


def norm(s):
    """Lowercase, split on every non-alphanumeric boundary, join with single spaces. Splitting on
    whitespace alone let an account glued into a URL hide inside one long token - five files carried the
    account and this gate reported none."""
    return " ".join(re.findall(r"[a-z0-9]+", s.lower()))


def tokens(line):
    return re.findall(r"[a-z0-9]+", line.lower())


def main():
    # Q447 and 2026-12-10: this gate held three digests and now holds one. The two that were removed were the
    # repository's own account and the account-plus-repository pair, and the page served from that account's
    # github.io address carries the name in every URL - the footer link to the source was the only thing the
    # gate could see and the last thing a visitor needs removed. The reason is written in protected-names.txt
    # beside the digests, not only in a commit message, because a narrowed check with no stated reason is
    # indistinguishable from one that was relaxed until it passed.

    if not DIGESTS.exists():
        print("check_protected: no digest file - this gate would pass by finding nothing")
        return 1
    digests = {l.strip() for l in DIGESTS.read_text().splitlines()
               if l.strip() and not l.lstrip().startswith("#")}
    if not digests:
        print("check_protected: the digest file is empty - this gate would pass by finding nothing")
        return 1
    scanned, hits = 0, []
    for p in sorted(ROOT.rglob("*")):
        if not p.is_file() or p.is_symlink():
            continue
        if any(part in SKIP_DIRS for part in p.parts):
            continue
        if p.suffix.lower() in SKIP_EXT:
            continue
        try:
            text = p.read_text()
        except (UnicodeDecodeError, OSError):
            continue
        scanned += 1
        for n, line in enumerate(text.splitlines(), 1):
            words = tokens(line)
            for i in range(len(words)):
                for k in (1, 2, 3):
                    if i + k > len(words):
                        break
                    cand = " ".join(words[i:i + k])
                    if hashlib.sha256(cand.encode()).hexdigest() in digests:
                        hits.append((p.relative_to(ROOT), n))
    if scanned == 0:
        print("check_protected: no text files were scanned - this gate would pass by finding nothing")
        return 1
    if hits:
        for rel, n in hits:
            print(f"check_protected: {rel}:{n}: a protected name appeared")
        return 1
    print(f"check_protected: {scanned} text files scanned, no protected name")
    return 0


if __name__ == "__main__":
    sys.exit(main())
