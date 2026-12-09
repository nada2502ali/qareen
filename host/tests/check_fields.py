#!/usr/bin/env python3
"""Every field the device persists is named in the inventory, and the inventory names nothing else.

The audit's field table counted 57 fields across five schemas and found two of them read. A table like that decays the moment
somebody adds a field, because nothing fails: the record grows a key, the doc does not, and the next reader of the doc
believes it is complete. This is the check that makes the table a thing that can fail.

The writers are the `\\"key\\":` occurrences under components/qareen/src - a key inside a C string literal, which is how
every record and every JSON body here is formatted. Readers are not this check's business: the inventory's third
column is a claim a person made, and this check only keeps the list of claims equal to the list of writes.

Two directions, both refused:
  - a key written in the source and absent from the inventory  (a field nobody has classified)
  - a key in the inventory that nothing writes                  (a claim about a field that no longer exists)
An empty inventory is a failure with its own sentence: a scan that compares nothing to nothing is not a pass.

Usage: check_fields.py [--list PATH] [--src PATH]
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

DEFAULT_LIST = str(Path(__file__).resolve().parent / "field_inventory.txt")
DEFAULT_SRC = str(Path(__file__).resolve().parents[2] / "components/qareen/src")
COLOUMNS = ("device", "offdevice", "none", "unknown")


def written(src):
    pat = r'\\"[a-z_0-9]+\\"[[:space:]]*:'
    out = subprocess.run(["grep", "-rn", "--include=*.c", "--include=*.h", "-oE", pat, src],
                         capture_output=True, text=True)
    if out.returncode not in (0, 1):
        raise SystemExit("check_fields: grep failed: %s" % out.stderr.strip())
    keys = {}
    for line in out.stdout.strip().split("\n"):
        if not line:
            continue
        f, ln, rest = line.split(":", 2)
        m = re.match(r'\\"([a-z_0-9]+)\\"', rest)
        if m:
            keys.setdefault(m.group(1), "%s:%s" % (f, ln))
    return keys


def nvs_written(src):
    """The keys the config layer stores, as `nvs:key` - the same question one store down.

    NVS is where a field lives when nobody formats a record: a key set through hb_config_set_* and never read back is
    as invisible as a JSON key, and it is the shape that produced the dead SSID."""
    pat = r'hb_config_set_(str|i32|u32|bool)\([^)]*\)'
    out = subprocess.run(["grep", "-rn", "--include=*.c", "-oE", pat, src],
                         capture_output=True, text=True)
    keys = {}
    for line in out.stdout.strip().split("\n"):
        if not line:
            continue
        f, ln, rest = line.split(":", 2)
        m = re.search(r'"([A-Za-z0-9_.]+)"', rest)
        if m:
            keys.setdefault("nvs:" + m.group(1), "%s:%s" % (f, ln))
    return keys


def listed(path):
    rows = {}
    bad = []
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.rstrip("\n")
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        parts = line.split("|")
        if len(parts) != 3:
            bad.append("%s:%d: a row is key|column|note, this one has %d field(s)" % (path, n, len(parts)))
            continue
        key, col, note = parts
        if col not in COLOUMNS:
            bad.append("%s:%d: column %r is not one of %s" % (path, n, col, ", ".join(COLOUMNS)))
        if key in rows:
            bad.append("%s:%d: %s is listed twice" % (path, n, key))
        rows[key] = (col, note)
    return rows, bad


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", default=DEFAULT_LIST)
    ap.add_argument("--src", default=DEFAULT_SRC)
    a = ap.parse_args()

    rows, bad = listed(a.list)
    if not rows:
        print("check_fields: NOT RUN - %s names no field; an inventory of nothing is not an inventory" % a.list)
        return 1
    keys = written(a.src)
    keys.update(nvs_written(a.src))
    if not keys:
        print("check_fields: NOT RUN - no writer found under %s; the scan found nothing to compare" % a.src)
        return 1
    for b in bad:
        print("FAIL " + b)
    for k in sorted(set(keys) - set(rows)):
        print("FAIL %s is written at %s and the inventory does not name it" % (k, keys[k]))
    for k in sorted(set(rows) - set(keys)):
        print("FAIL the inventory names %s and nothing writes it" % k)
    if bad or set(keys) != set(rows):
        print("check_fields: %d written, %d listed" % (len(keys), len(rows)))
        return 1
    counts = {c: sum(1 for col, _ in rows.values() if col == c) for c in COLOUMNS}
    print("check_fields: %d field(s) written, %d listed, and the lists agree; %s"
          % (len(keys), len(rows), ", ".join("%s %d" % (c, counts[c]) for c in COLOUMNS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
