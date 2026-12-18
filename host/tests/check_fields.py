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

And a third direction, which is item 4: the counts cannot get worse. The inventory's header line declares how many
fields the device reads, how many a client outside this tree reads, and how many nothing reads. `none` and `unknown`
may fall and may not rise; `device` may rise and may not fall. Without that line a field can be added with no reader
and the inventory can be updated to match it, which is a table that records the decay instead of stopping it.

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
# The counts that may not get worse. `none` and `unknown` are debt; `device` is the thing the debt is measured against.
DEBT = ("none", "unknown")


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
    # The 18 Dec audit added hb_config_set_*_proven() - the same write with the store read back - so a write site
    # that proves itself is still a write site. Without this the five keys moved onto the proven form read as fields
    # nobody writes, which is the inventory going blind to a refactor rather than a field going missing.
    pat = r'hb_config_set_(str|i32|u32|bool)(_proven)?\([^)]*\)'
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


def declared(path):
    """The `# counts: device=19 ...` line, or None. A gate that cannot fail on growth is not the rule."""
    for line in open(path, encoding="utf-8"):
        if line.startswith("# counts:"):
            out = {}
            for part in line.split(":", 1)[1].replace(",", " ").split():
                if "=" in part:
                    k, v = part.split("=", 1)
                    if k in COLOUMNS and v.isdigit():
                        out[k] = int(v)
            return out
    return None


# A site that reads the key rather than writing it: a parse or a get, or a format that consumes it.
READ = __import__("re").compile(r"sscanf|strstr|strcmp|strncmp|strchr|hb_config_get|atoi|strtoul|strtod|json|parse|%[0-9]*\[|%\d*[du]|%64")


def reader_sites(src, keys):
    """Where each key appears, so the `device` claim can be checked against the source rather than believed.

    The key is written as `\\"key\\":` in a format string and read as `\\"key\\":` in a parse, so the occurrence
    alone does not say which. A site counts as a reader when the line it is on parses or fetches something."""
    import re as _re
    pat = "|".join(re.escape('\\"' + k.replace("nvs:", "") + '\\"') + "|" + re.escape('"' + k.replace("nvs:", "") + '"')
                    for k in keys)
    out = subprocess.run(["grep", "-rn", "--include=*.c", "--include=*.h", "-E", pat, src],
                         capture_output=True, text=True)
    sites = {k: [] for k in keys}
    for line in out.stdout.split("\n"):
        if not line:
            continue
        f, ln, rest = line.split(":", 2)
        for k in keys:
            kk = k.replace("nvs:", "")
            if ('\\"' + kk + '\\"') in rest or ('"' + kk + '"') in rest:
                sites[k].append((f, int(ln), rest.strip()))
    return sites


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
    want = declared(a.list)
    if want is None:
        print("check_fields: FAIL - %s has no '# counts:' line, so a field with no reader can be added and the "
              "inventory updated to match it" % a.list)
        return 1
    grew = [c for c in DEBT if counts[c] > want.get(c, 0)]
    for c in grew:
        print("FAIL %s went from %d to %d: a field with no reader was added, and that is the decay this line is for"
              % (c, want.get(c, 0), counts[c]))
    if counts["device"] < want.get("device", 0):
        print("FAIL device fell from %d to %d: a reader was removed" % (want.get("device", 0), counts["device"]))
        grew.append("device")
    if grew:
        print("check_fields: %d written, %d listed" % (len(keys), len(rows)))
        return 1
    # Item 4: the `device` column is a claim that something on the device reads this key. Checked, not believed.
    sites = reader_sites(a.src, list(rows))
    def reads(line, kk):
        """A site reads the key when it parses or fetches something and is not only the writer's escaped key."""
        if not READ.search(line):
            return False
        writer = re.search(r'\\"' + re.escape(kk) + r'\\"\s*:', line)
        if writer and not re.search(r"sscanf|fscanf|strstr|hb_config_get", line):
            return False
        return True

    unread = [k for k, (col, _) in rows.items()
              if col == "device" and not any(reads(s[2], k.replace("nvs:", "")) for s in sites.get(k, []))]
    for k in sorted(unread):
        print("FAIL %s is listed as read on the device and no site in the source reads it" % k)
    if unread:
        print("check_fields: %d field(s) claim a reader that is not there" % len(unread))
        return 1
    print("check_fields: %d field(s) written, %d listed, and the lists agree; %s"
          % (len(keys), len(rows), ", ".join("%s %d" % (c, counts[c]) for c in COLOUMNS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
