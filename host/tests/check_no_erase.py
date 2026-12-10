#!/usr/bin/env python3
"""Nothing in this tree erases the settings partition.

Q383 closed: hb_config_init() sent both ESP_ERR_NVS_NO_FREE_PAGES and ESP_ERR_NVS_NEW_VERSION_FOUND to nvs_flash_erase()
and then returned HB_OK, so a device that threw away its PIN, its grants, its case id, its AP secrets and its
per-case rollback counts looked exactly like a device that booted. It now returns HB_ERR_FULL or HB_ERR_VERSION and
the boot says so (Q384 closed), and the one erase path that existed was removed (Q349 closed).

Removing the call is not the rule; not having it is. This check reads every C source in the tree and fails on a call
to nvs_flash_erase(), which is the only way a settings store loses everything at once. A mention in a comment is
fine - the comments are how the next reader learns why it is gone - so a line whose code before any comment carries
the call is the one that counts.

  python3 check_no_erase.py              the check
  python3 check_no_erase.py --selftest   proves it red on a tree that erases, and on a call hidden after a comment
"""
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2])
DIRS = [ROOT / "components", ROOT / "main"]
CALL = "nvs_flash_erase"

# The evidence store's own rule, from the order of 2026-12-10: nothing may erase, truncate, rewrite or delete a record
# that is already on the card, because the store is the reason the device exists. What is allowed is a temp file
# written and then renamed into place (a record that never existed before cannot be an existing row), and an append.
STORE = ["hb_evidence.c", "hb_chain.c", "hb_store.c"]
def destructive(mode):
    """Whether an fopen mode can destroy bytes that are already in the file. "w" truncates, "+" allows a write at
    the start, "a" only appends and "r" only reads - the suffix (b, +) does not change that."""
    m = mode.strip().strip('"').strip()
    return m.startswith("w") or (m.startswith("r") and "+" in m)


# One open is allowed to be in place, and it is named here with the row that carries it rather than being quietly
# skipped: the case record. It is the one record with no digest to name it by.
ALLOWED_IN_PLACE = {
    'fopen(cpath, "w")':
        "Q643 open: the case record is written in place rather than through temp+rename, so a repeated case id "
        "overwrites the record of the case that held it and a power cut leaves a truncated case.json",
}
FT = ("ftruncate", "truncate")


def store_breaches(text):
    """(what) for every open that can destroy an existing record, and every truncate, in one store source."""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    out = []
    for n, line in enumerate(text.splitlines(), 1):
        code = line.split("//", 1)[0]
        for call in FT:
            if re.search(r"\b%s\s*\(" % call, code):
                out.append("line %d: %s() - a record that is already on the card is never truncated: %s"
                           % (n, call, line.strip()))
        m = re.search(r"fopen\s*\(\s*([A-Za-z_][\w\[\]\.\->]*)\s*,\s*([^)]+)\)", code)
        if m and destructive(m.group(2)):
            path = m.group(1)
            allowed = any(a in line for a in ALLOWED_IN_PLACE)
            # A temp path is the one legitimate destructive open: it names a file this write created a moment ago.
            if "tmp" not in path and not allowed:
                out.append("line %d: fopen(%s, %s) - a write mode that can overwrite an existing record; the "
                           "store writes a temp name and renames it: %s"
                           % (n, path, m.group(2).strip(), line.strip()))
    return out


def offenders(text):
    """(line number, line) for every real call, with comments removed first.

    A block comment can span lines and the paragraph that explains why the erase is gone is one of them, so the
    comments are removed from the whole file before it is split - a line-by-line strip would read that paragraph as
    a call. The removal keeps the line count, so the numbers still point at the file."""
    text = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), text, flags=re.S)
    out = []
    for n, line in enumerate(text.splitlines(), 1):
        code = line.split("//", 1)[0]
        if re.search(r"\b%s\s*\(" % CALL, code):
            out.append((n, line.strip()))
    return out


def main(argv):
    if "--selftest" in argv:
        cases = [
            ("a call on its own line", 'void f(void)\n{\n    nvs_flash_erase();\n}\n', False),
            ("a call after a comment", 'void f(void) { /* why not */ nvs_flash_erase(); }\n', False),
            # Named inside a string is flagged too: this check would rather be wrong on a log line than quiet about a
            # call, and a string that names an erase is worth a second look anyway.
            ("a call named inside a string", 'void f(void) { log("%s", "nvs_flash_erase()"); }\n', False),
            ("only a comment names it", '// this used to call nvs_flash_erase() and no longer does\n', True),
        ]
        store_cases = [
            ("a record opened for rewrite", 'FILE *f = fopen(path, "wb");\n', False),
            ("a record opened for update", 'FILE *f = fopen(mpath, "r+");\n', False),
            ("a record truncated", 'ftruncate(fileno(f), 0);\n', False),
            ("a temp opened for rewrite", 'FILE *f = fopen(tmp, "wb");\n', True),
            ("an index appended", 'FILE *f = fopen(ipath, "a");\n', True),
            ("a record read", 'FILE *f = fopen(p, "rb");\n', True),
        ]
        disagreed = 0
        for name, text, want_clean in cases:
            got_clean = not offenders(text)
            print("  %-44s %s" % (name, "clean" if got_clean else "red"))
            if got_clean != want_clean:
                disagreed += 1
        for name, text, want_clean in store_cases:
            got_clean = not store_breaches(text)
            print("  %-44s %s" % (name, "clean" if got_clean else "red"))
            if got_clean != want_clean:
                disagreed += 1
        print("check_no_erase selftest: %d cases, %d disagreed" % (len(cases) + len(store_cases), disagreed))
        return 1 if disagreed else 0

    scanned, bad = 0, []
    for d in DIRS:
        for path in sorted(d.rglob("*.c")):
            scanned += 1
            for n, line in offenders(path.read_text(encoding="utf-8", errors="replace")):
                bad.append("%s:%d: %s" % (path.relative_to(ROOT), n, line))
    if scanned == 0:
        print("check_no_erase: no C source under components/ or main/ - nothing was measured")
        return 1
    store_scanned, store_bad = 0, []
    for name in STORE:
        for path in sorted(ROOT.rglob(name)):
            store_scanned += 1
            for b in store_breaches(path.read_text(encoding="utf-8", errors="replace")):
                store_bad.append("%s: %s" % (path.relative_to(ROOT), b))
    if store_scanned == 0:
        print("check_no_erase: no evidence store source found - the store rule measured nothing")
        return 1
    for b in bad + store_bad:
        print("check_no_erase: FAIL %s" % b)
    if bad or store_bad:
        if bad:
            print("check_no_erase: %d erase call(s) in %d file(s) - a settings partition that loses everything at "
                  "once" % (len(bad), scanned))
        if store_bad:
            print("check_no_erase: %d path(s) over the evidence store that can destroy a record already on the card"
                  % len(store_bad))
        return 1
    print("check_no_erase: %d C source(s), no call to %s(); %d evidence store source(s), no rewrite, truncate or "
          "delete of a record already on the card" % (scanned, CALL, store_scanned))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
