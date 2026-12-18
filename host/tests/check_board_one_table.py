#!/usr/bin/env python3
"""A board's capabilities come from its manifest, and from nowhere else.

The render harness used to keep its own table - s_host[] in hb_caps.c, one row per board carrying a device bitmask
and a panel size - beside the manifests, and it had drifted in four of its six rows while check_board_manifest.py
reported that the lists agreed, because that check compared membership and not the bits:

  cardputer          the harness gave it HB_DEV_IR; no manifest declares an IR part on that board
  t-embed-cc1101     the harness gave it HB_DEV_BATTERY | HB_DEV_FUEL_GAUGE; the manifest declared neither, while
                     the vendor names a BQ27220 on the I2C bus (docs/BOARD_PINS_SOURCES.md)
  t-display-s3       the manifest declares HB_DEV_BATTERY; the harness withheld it
  t-watch-s3         a row with no manifest, no pin map and no input anywhere in the tree

The drift was not symmetric, which is the reason the fix was deletion rather than reconciliation: on the CC1101 board
the harness was ahead of the manifest and on the Cardputer it was behind, so copying either into the other deletes a
true row or invents a part. A second owner of one fact disagrees again the next time either side is edited.

This check holds three things:

  1. no C file outside the generated table pairs a quoted board id with a device bitmask - that is the shape of a
     second board table, and it is the shape that drifted;
  2. the harness's capability answer resolves through the generated table (hb_profile_by_id) and reads HB_BOARD,
     so there is one source rather than a copy;
  3. an id that is not in the table still stops the run (exit 2). That is Q232's guarantee: a harness that quietly
     substitutes another panel renders a frame about a device nobody asked for.

What it cannot see: whether a manifest's bits are true of the board. Only the board can say that.

    python3 check_board_one_table.py [--selftest]
"""
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(os.environ.get("QAREEN_ROOT") or Path(__file__).resolve().parents[2])
MANIFESTS = ROOT / "components/qareen/boards/manifests"
GENERATED = ROOT / "components/qareen/boards/hb_manifest_gen.c"
CAPS = ROOT / "components/qareen/src/core/hb_caps.c"
SCAN = ROOT / "components/qareen"

DEV = re.compile(r"\bHB_DEV_[A-Z0-9_]+\b")
HOST_BLOCK = re.compile(r"#ifdef\s+HB_HOST_BUILD(.*?)#else", re.S)


def board_ids():
    ids = set()
    for f in sorted(MANIFESTS.glob("*.json")):
        try:
            ids.add(str(json.loads(f.read_text(encoding="utf-8"))["id"]))
        except (OSError, ValueError, KeyError) as e:
            sys.exit("check_board_one_table: %s cannot be read as a manifest (%s) - an empty board list would make "
                     "every scan below find nothing" % (f, e))
    if not ids:
        sys.exit("check_board_one_table: no manifests under %s - a scan of no boards is not a pass" % MANIFESTS)
    return ids


def strip_comments(text):
    """C comments out, so a comment that names the function this check looks for cannot satisfy it."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def is_comment(line):
    s = line.lstrip()
    return s.startswith("//") or s.startswith("*") or s.startswith("/*")


def second_tables(ids, scan_root=None):
    """(file, line number, board id, the line) for every line that pairs a board id with a device mask."""
    scan_root = Path(scan_root or SCAN)
    generated = (Path(scan_root) / "boards/hb_manifest_gen.c").resolve()
    bad = []
    for p in sorted(scan_root.rglob("*.c")):
        if p.resolve() == generated:
            continue                      # the generated table IS the manifests, one row per file
        try:
            text = p.read_text(encoding="utf-8", errors="replace")
        except OSError as e:
            sys.exit("check_board_one_table: cannot read %s (%s)" % (p, e.strerror))
        for n, line in enumerate(text.splitlines(), 1):
            if is_comment(line) or not DEV.search(line):
                continue
            for b in sorted(ids):
                if '"%s"' % b in line:
                    bad.append((p, n, b, line.strip()))
    return bad


def host_source_problems(caps=None):
    caps = Path(caps or CAPS)
    try:
        text = caps.read_text(encoding="utf-8")
    except OSError as e:
        return ["%s cannot be read (%s) - the harness's capability answer is not in the tree"
                % (caps, e.strerror)]
    m = HOST_BLOCK.search(text)
    if not m:
        return ["%s has no '#ifdef HB_HOST_BUILD ... #else' block - the harness branch this check reads is gone, "
                "which is not the same as the branch being right" % caps]
    block = strip_comments(m.group(1))
    out = []
    if "hb_profile_by_id(" not in block:
        out.append("%s: the host branch of hb_caps_active() does not resolve the board through hb_profile_by_id(), "
                   "so the capability set it answers with is not the manifest's" % caps)
    if 'getenv("HB_BOARD")' not in block:
        out.append("%s: the host branch does not read HB_BOARD - the board a run draws would not be the board it "
                   "was told to draw" % caps)
    if not re.search(r"exit\s*\(\s*2\s*\)", block):
        out.append("%s: the host branch no longer stops the run on an id the table does not have (Q232): a harness "
                   "that substitutes another panel renders a frame about a device nobody asked for" % caps)
    return out


def run(ids):
    problems = []
    for p, n, b, line in second_tables(ids):
        problems.append("%s:%d: a second board table - this line pairs the board id '%s' with a device mask "
                        "(%s). A board's capabilities come from its manifest; the generated table is the only "
                        "place a mask is written, and tools/boardgen.py is what writes it"
                        % (p.relative_to(ROOT) if str(p).startswith(str(ROOT)) else p, n, b, line))
    problems += host_source_problems()
    return problems


def plant(tmp, caps_text, ids):
    """A tree with the real manifests and a planted hb_caps.c, so the plant goes through this check's own code."""
    root = Path(tmp)
    core = root / "components/qareen/src/core"
    core.mkdir(parents=True, exist_ok=True)
    (core / "hb_caps.c").write_text(caps_text, encoding="utf-8")
    boards = root / "components/qareen/boards"
    boards.mkdir(parents=True, exist_ok=True)
    (boards / "manifests").symlink_to(MANIFESTS.resolve())
    (boards / "hb_manifest_gen.c").write_text("/* planted: no table */\n", encoding="utf-8")
    return root


def selftest():
    """Each case is a defect this check exists for, planted and required to fail by name."""
    ids = board_ids()
    real = CAPS.read_text(encoding="utf-8")
    fails = 0

    def case(name, text, want):
        nonlocal fails
        with tempfile.TemporaryDirectory() as tmp:
            root = plant(tmp, text, ids)
            got = subprocess.run([sys.executable, str(Path(__file__).resolve()), "--root", str(root)],
                                 capture_output=True, text=True)
        if got.returncode == 0:
            print("  FAIL selftest %s: the plant passed" % name)
            fails += 1
        elif want not in got.stdout:
            print("  FAIL selftest %s: refused, but not for the planted reason (%r not in the output)"
                  % (name, want))
            print(got.stdout.strip()[:400])
            fails += 1

    drifted = real.replace("    hb_profile_select(b);",
                           '    hb_profile_select(b);\n    { static const hb_caps_t s_plant[] = {\n'
                           '        { "cardputer", HB_DEV_KEYBOARD | HB_DEV_IR, 240, 135 } }; (void)s_plant; }')
    case("a drifted harness row", drifted, "a second board table")
    case("a capability answer that does not come from the table",
         real.replace("hb_profile_by_id(b)", "hb_profile_active()"), "hb_profile_by_id")
    case("no refusal on an unknown board",
         real.replace("exit(2)", "(void)0"), "stops the run")
    if fails:
        print("check_board_one_table: selftest FAILED - %d plant(s) not refused as named" % fails)
        return 1
    print("check_board_one_table: selftest - 3 plants, each refused by name")
    return 0


def main(argv):
    global ROOT, MANIFESTS, GENERATED, CAPS, SCAN
    if "--root" in argv:
        ROOT = Path(argv[argv.index("--root") + 1]).resolve()
        MANIFESTS = ROOT / "components/qareen/boards/manifests"
        GENERATED = ROOT / "components/qareen/boards/hb_manifest_gen.c"
        CAPS = ROOT / "components/qareen/src/core/hb_caps.c"
        SCAN = ROOT / "components/qareen"
    if "--selftest" in argv:
        return selftest()
    ids = board_ids()
    problems = run(ids)
    if problems:
        print("check_board_one_table: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_board_one_table: one table - %d boards, every capability set read from the generated manifest "
          "table, and no C file pairs a board id with a device mask" % len(ids))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
