#!/usr/bin/env python3
"""The board-selection check (a closed finding): every list that names a board names the same boards, in one order.

Static: no build, no render, no network. Run it against a tree:

    QAREEN_ROOT=<tree> python3 host/tests/check_board_manifest.py

Why it exists. Five lists in this tree name boards, and a board missing from one of them does not
fail anything - it renders, builds and ships as something else:

  main/Kconfig.projbuild:5-23      the six options a firmware can be built for
  components/qareen/boards/manifests/*.json
                                   the source of truth boardgen.py reads, and the list sweep.sh renders
  components/qareen/boards/hb_manifest_gen.c
                                   the generated profile table and the selector that maps a CONFIG symbol
                                   to a table row; a wrong index here builds a firmware for another panel
  components/qareen/src/core/hb_caps.c  s_host[], the panel the render harness pretends to be

The history this encodes: Q232 is in the tree as a comment - s_host had no t-embed-cc1101 row, the
harness answered with s_host[0], and every frame that board ever had was a picture of a t-deck. A
list that is one board short is not a style problem; it is a measurement of a panel nobody asked for.

Two exceptions are read from the tree rather than typed here, so neither can drift:
  - a manifest with HB_PANEL_NONE (or a zero panel size) is the safe profile, which has no panel to
    draw and therefore needs no s_host row; the check names it and quotes its own doc line;
  - an s_host row with no manifest is allowed only when it is named in NOT_A_TARGET with a reason.

What it cannot see, stated rather than implied: it reads lists, not behaviour. It does not prove the
firmware selects the right profile at runtime, that a pin map is correct, or that a manifest's
numbers match the board's schematic. Those need a build and a device. It proves only that no list
disagrees with another, and that the generated table is the one these manifests produce.
"""
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(os.environ.get("QAREEN_ROOT") or Path(__file__).resolve().parents[2])

KCONFIG = ROOT / "main/Kconfig.projbuild"
MANIFEST_DIR = ROOT / "components/qareen/boards/manifests"
GEN_C = ROOT / "components/qareen/boards/hb_manifest_gen.c"
CAPS_C = ROOT / "components/qareen/src/core/hb_caps.c"

# A board the harness can draw that is not a target, with the reason it is allowed to exist. The reason
# is required: an exception nobody can read is silence with a comment over it.
NOT_A_TARGET = {
    "t-watch-s3": "D97: no pin map and no input for this board anywhere in the tree; the row exists only "
                  "because the harness draws 240x240 frames and that is the layout evidence for a panel "
                  "that size. A person cannot operate a t-watch-s3 with this firmware",
}


def read(path):
    try:
        return path.read_text(encoding="utf-8")
    except OSError as e:
        sys.exit("check_board_manifest: NOT RUN - cannot read %s (%s)" % (path, e.strerror))


def kconfig_boards(problems):
    """The options inside the board choice, and the default. An option outside the choice is not a board."""
    rel = KCONFIG.relative_to(ROOT)
    text = read(KCONFIG)
    m = re.search(r"^choice\s+HB_BOARD_SELECT\b(.*?)^endchoice", text, re.S | re.M)
    if not m:
        problems.append("%s: no 'choice HB_BOARD_SELECT ... endchoice' block - the board options are not "
                        "declared in one choice, so nothing here can be checked" % rel)
        return [], None
    block = m.group(1)
    ids = [s.lower().replace("_", "-") for s in re.findall(r"^\s*config\s+HB_BOARD_(\w+)", block, re.M)]
    d = re.search(r"^\s*default\s+HB_BOARD_(\w+)", block, re.M)
    default = d.group(1).lower().replace("_", "-") if d else None
    if not ids:
        problems.append("%s: the choice declares no config HB_BOARD_* option" % rel)
    if default is None:
        problems.append("%s: the choice names no default board, so a build with no symbol falls to the safe "
                        "profile and nothing says that was intended" % rel)
    elif default not in ids:
        problems.append("%s: the default names '%s' and the choice declares no such option" % (rel, default))
    return ids, default


def manifest_boards(problems):
    """(id -> stem, fields) for every manifest, plus the stems in the order boardgen.py emits them.

    boardgen.py sorts the file names, not the ids, and 't-embed-cc1101.json' sorts before 't-embed.json'
    because '-' precedes '.'. The table order is compared against that order, so it is read the same way
    the generator reads it rather than from a second guess at what sorting means.
    """
    if not MANIFEST_DIR.is_dir():
        sys.exit("check_board_manifest: NOT RUN - %s is missing" % MANIFEST_DIR)
    rel = MANIFEST_DIR.relative_to(ROOT)
    files = sorted(MANIFEST_DIR.glob("*.json"))
    if not files:
        problems.append("%s: no manifests - a tree with no board manifest renders nothing, and the sweep "
                        "would report a clean run over zero boards" % rel)
    boards, order = {}, []
    for f in files:
        try:
            fields = json.loads(f.read_text(encoding="utf-8"))
        except (OSError, ValueError) as e:
            problems.append("%s: cannot be read as JSON (%s)" % (f.relative_to(ROOT), e))
            continue
        bid = str(fields.get("id", "")).strip().strip('"')
        if not bid:
            problems.append("%s: no id field - the manifest names no board, so the table row it produces is "
                            "selected by nothing" % f.relative_to(ROOT))
            continue
        if bid != f.stem:
            problems.append("%s: the file is named '%s' and the manifest's id is '%s' - the sweep renders the file "
                            "name and the firmware selects the id, so one of them is measuring a board the other "
                            "does not name" % (f.relative_to(ROOT), f.stem, bid))
        if bid in boards:
            problems.append("%s: board id '%s' is already declared by %s.json - two manifests, one CONFIG symbol, "
                            "and the second is unreachable" % (f.relative_to(ROOT), bid, boards[bid][0]))
        boards[bid] = (f.stem, fields)
        order.append(f.stem)
    return boards, order


def generated_table(problems):
    """The profile order, the selector chain and the safe index, from the generated C."""
    text = read(GEN_C)
    rel = GEN_C.relative_to(ROOT)
    order = re.findall(r'^\s*\.id = "([^"]+)"', text, re.M)
    if not order:
        problems.append("%s: no .id rows - the profile table is empty or not in the shape boardgen.py emits" % rel)
    chain = re.findall(r"#(?:if|elif)\s+CONFIG_HB_BOARD_(\w+)\s*\n\s*return\s+&s_profiles\[(\d+)\]\s*;\s*/\*\s*([^*]+?)\s*\*/",
                       text)
    if not chain:
        problems.append("%s: no selector branches of the form '#if CONFIG_HB_BOARD_X / return &s_profiles[N]; "
                        "/* id */' - the selector cannot be checked against the table" % rel)
    safe = re.search(r"#define\s+HB_SAFE_PROFILE_INDEX\s+(\d+)", text)
    return order, [(s, int(n), c) for s, n, c in chain], (int(safe.group(1)) if safe else None), rel


def caps_rows(problems):
    """The boards the render harness can pretend to be."""
    text = read(CAPS_C)
    m = re.search(r"s_host\[\]\s*=\s*\{(.*?)\n\};", text, re.S)
    if not m:
        problems.append("%s: no s_host[] table - the harness has no board list this check can read"
                        % CAPS_C.relative_to(ROOT))
        return []
    return re.findall(r'\{\s*"([^"]+)"\s*,', m.group(1))


def has_panel(fields):
    """Does this manifest describe a panel the harness could draw?"""
    bus = str(fields.get("panel_bus", "")).strip().strip('"')
    w = str(fields.get("width", "0")).strip().strip('"')
    h = str(fields.get("height", "0")).strip().strip('"')
    return bus != "HB_PANEL_NONE" and w not in ("0", "") and h not in ("0", "")


def main():
    problems = []
    kc, default = kconfig_boards(problems)
    boards, order = manifest_boards(problems)
    table, chain, safe_idx, rel_gen = generated_table(problems)
    caps = caps_rows(problems)

    kc_set, mf_set = set(kc), set(boards)

    for b in sorted(mf_set - kc_set):
        problems.append("manifest '%s' has no option in %s: the sweep renders it and no firmware can be built for "
                        "it, so every frame it produces is a panel the product cannot select"
                        % (b, KCONFIG.relative_to(ROOT)))
    for b in sorted(kc_set - mf_set):
        problems.append("%s offers an option for '%s' and %s has no manifest for it: selecting it builds a firmware "
                        "whose profile does not exist, and boardgen.py cannot emit its row"
                        % (KCONFIG.relative_to(ROOT), b, MANIFEST_DIR.relative_to(ROOT)))

    # boardgen.py emits the rows in sorted file-name order and the selector indexes into that order. A table in
    # another order is not wrong by itself - the selector carries the index - but it means the generated file was
    # edited, which is the thing that once made kb_sel read { 11, 9, 8 } where the generator writes { 8, 9, 11 }.
    if table and order and table != order:
        problems.append("%s: the profile rows are %s and the manifests produce %s - the generated table does not "
                        "come from these manifests; run tools/boardgen.py" % (rel_gen, table, order))

    seen = {}
    for sym, idx, comment in chain:
        if idx >= len(table):
            problems.append("%s: the selector returns &s_profiles[%d] for CONFIG_HB_BOARD_%s and the table has %d rows"
                            % (rel_gen, idx, sym, len(table)))
            continue
        if table[idx] != comment:
            problems.append("%s: CONFIG_HB_BOARD_%s returns row %d and comments it as '%s', but row %d is '%s' - a "
                            "firmware built for this symbol gets another board's panel"
                            % (rel_gen, sym, idx, comment, idx, table[idx]))
        if sym.lower().replace("_", "-") != table[idx]:
            problems.append("%s: the branch for row %d ('%s') tests CONFIG_HB_BOARD_%s, which is not the symbol that "
                            "board's id produces" % (rel_gen, idx, table[idx], sym))
        if table[idx] in seen:
            problems.append("%s: '%s' is selected twice (%s and %s)"
                            % (rel_gen, table[idx], seen[table[idx]], sym))
        seen[table[idx]] = sym
    for b in sorted(mf_set - set(seen)):
        problems.append("%s: no selector branch names '%s' - selecting its option falls through to the safe profile, "
                        "which is the Q232 class: a build that ships as a board it is not" % (rel_gen, b))

    if safe_idx is None:
        problems.append("%s: no HB_SAFE_PROFILE_INDEX - the fallback profile is a table position nobody states"
                        % rel_gen)
    elif safe_idx >= len(table) or table[safe_idx] != "safe-s3":
        problems.append("%s: HB_SAFE_PROFILE_INDEX is %s and that row is '%s', not 'safe-s3' - a build with no board "
                        "symbol ships as some other panel"
                        % (rel_gen, safe_idx, table[safe_idx] if safe_idx < len(table) else "past the end of the table"))

    caps_set, excused = set(caps), []
    for b in sorted(mf_set - caps_set):
        stem, fields = boards[b]
        if not has_panel(fields):
            excused.append("%s (%s)" % (b, str(fields.get("doc", "")).strip().strip('"') or "no panel"))
            continue
        problems.append("%s: no s_host row for '%s' - the harness cannot draw that board, and before Q232 it drew a "
                        "t-deck frame under the name instead" % (CAPS_C.relative_to(ROOT), b))
    for b in sorted(caps_set - mf_set):
        if b not in NOT_A_TARGET:
            problems.append("%s: s_host row '%s' is not a manifest and not a documented non-target - either the "
                            "manifest is missing or the row is a board nobody declared"
                            % (CAPS_C.relative_to(ROOT), b))
        elif not NOT_A_TARGET[b].strip():
            problems.append("%s: s_host row '%s' is excused with a blank reason" % (CAPS_C.relative_to(ROOT), b))

    if problems:
        print("check_board_manifest: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_board_manifest: %d boards agree across %s, %s, %s and s_host[] (default %s, safe index %d)"
          % (len(boards), KCONFIG.relative_to(ROOT), MANIFEST_DIR.relative_to(ROOT), rel_gen, default, safe_idx))
    for e in excused:
        print("  no s_host row required: %s - its manifest declares no panel" % e)
    for b in sorted(caps_set - mf_set):
        print("  s_host row with no manifest, allowed: %s - %s" % (b, NOT_A_TARGET[b].split(":")[0]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
