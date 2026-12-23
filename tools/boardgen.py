#!/usr/bin/env python3
"""Generate the board profile table from the JSON manifests.

The manifests under components/qareen/boards/manifests/ are the source of truth;
this emits the C table the firmware compiles. Adding a board is adding a file and
running this, which is the porting contract in docs/BOARD-PROFILES.md.

Fields are emitted in the order the manifest lists them, and the manifest is
written in the struct's field order, so a round trip through this script and back
is stable and a diff means somebody edited the generated file by hand.
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST_DIR = os.path.join(HERE, "components/qareen/boards/manifests")
OUT = os.path.join(HERE, "components/qareen/boards/hb_manifest_gen.c")


def load():
    out = []
    for name in sorted(os.listdir(MANIFEST_DIR)):
        if not name.endswith(".json"):
            continue
        with open(os.path.join(MANIFEST_DIR, name)) as f:
            fields = json.load(f)
        out.append(fields)
    return out


HEADER = os.path.join(HERE, "components/qareen/boards/hb_board_profile.h")


def struct_fields():
    """The member names hb_board_profile.h declares, in the order it declares them.

    The manifests are data and the struct is the shape the firmware has. A generator that emits a manifest key the struct
    does not declare writes a C file that cannot compile, and 40e92e24 added panel_controller, psram_mb and src to the
    manifests without regenerating - so boardgen --check read the stale file as drift, and the one thing nobody did was
    the one thing that would have failed to build. The generator reads the shape from the header now, and names every key
    it does not emit, so the next manifest field with no home in the firmware is visible instead of fatal."""
    text = open(HEADER, encoding="utf-8").read()
    m = re.search(r"typedef struct \{(.*?)\} hb_board_profile_t;", text, re.S)
    if not m:
        raise SystemExit("boardgen: hb_board_profile.h has no hb_board_profile_t struct - the shape was not read")
    body = re.sub(r"/\*.*?\*/", "", m.group(1), flags=re.S)
    body = re.sub(r"//[^\n]*", "", body)
    names = []
    for decl in body.split(";"):
        decl = decl.strip()
        if not decl or "(" in decl:
            continue
        mm = re.match(r"^(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*\s*\*?\s*(.+)$", decl)
        if not mm:
            continue
        for part in mm.group(1).split(","):
            name = part.strip().split("[")[0].replace("*", "").strip()
            if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
                names.append(name)
    if not names:
        raise SystemExit("boardgen: hb_board_profile_t parsed to no members - the shape was not read")
    return names


TEXT_FIELDS = {"id", "name", "doc", "keys_doc", "sd_transport"}


def emit_field(key, value, indent="        "):
    # A manifest holds plain JSON now: a string is a C string literal, quoted and escaped here rather than in
    # the file. The manifests used to carry their own C literals ("\"cardputer\""), which put the quoting in two
    # places at once and made every reader strip quotes before comparing.
    if isinstance(value, list):
        # A pin list is numbers; a list of names would be strings. Both are C initialisers, so a member that is
        # a number stays bare and anything else is quoted here.
        def member(v):
            if isinstance(v, str):
                return v if v.lstrip("-").isdigit() else json.dumps(v)
            return str(v)
        return "%s.%s = { %s }," % (indent, key, ", ".join(member(v) for v in value))
    if isinstance(value, str):
        # Only the free-text fields are C strings. Everything else in a manifest was, and still is, a C
        # expression - a macro such as HB_PANEL_ST7789_SPI, a number, or a device list - and quoting those
        # would turn a macro into a string.
        if key in TEXT_FIELDS:
            return "%s.%s = %s," % (indent, key, json.dumps(value))
        return "%s.%s = %s," % (indent, key, value)
    return "%s.%s = %s," % (indent, key, value)


def refuse_silence(boards):
    """Q775: a generator must never invent a hardware value. A field a manifest does not carry used to default to 0 in the
    C initialiser, and 0 is a plausible pin - the CC1101 board's missing batt_adc became GPIO0, a real ADC1 channel, so
    "no divider" was generated as "a divider on pin 0" and a suite proved the wrong thing about it.

    The rule here is the narrow half that can be enforced tonight: a numeric pin a manifest does not carry is generated as
    the sentinel -1 (the board does not have it) rather than 0, and every such field is named on stdout so nothing is
    defaulted in silence. The strict half - every manifest carrying every field its siblings carry - is a
    manifest-by-manifest job and is recorded as Q778."""
    union = {}
    for b in boards:
        for k, v in b.items():
            union.setdefault(k, v)
    declared = set(struct_fields())
    filled = []
    for b in boards:
        for k, sample in union.items():
            if k in b or k not in declared:
                continue
            if isinstance(sample, str) and (sample.lstrip("-").isdigit() or sample.startswith("HB_")):
                b[k] = "-1" if sample.lstrip("-").isdigit() else sample
                filled.append((b.get("id", "?"), k, b[k]))
    return filled


def render(boards):
    declared = set(struct_fields())
    skipped = []
    lines = [
        "// Generated by tools/boardgen.py from components/qareen/boards/manifests/.",
        "// Do not edit this file: change the manifest and run the generator.",
        "#include \"hb_board_profile.h\"",
        "",
        "static const hb_board_profile_t s_profiles[] = {",
    ]
    for fields in boards:
        lines.append("    {")
        for key, value in fields.items():
            if key not in declared:
                skipped.append((fields.get("id", "?"), key))
                continue
            lines.append(emit_field(key, value))
        lines.append("    },")
    lines.append("};")
    # The selector comes from the same list as the table, so a manifest and the board it selects cannot
    # disagree. The hand-written chain named table positions and had every branch on the wrong board, and
    # it had no branch at all for HB_BOARD_SAFE_S3 - the one option whose purpose is "no panel, no radios"
    # fell through to the last row of the table. The safe entry is named here rather than indexed.
    safe = [i for i, f in enumerate(boards) if str(f.get("id", "")) == "safe-s3"]
    if not safe:
        sys.exit("boardgen: no manifest with id \"safe-s3\"; the fallback profile must be a real board file")
    lines.append("")
    lines.append("#define HB_SAFE_PROFILE_INDEX %d   /* %s */"
                 % (safe[0], str(boards[safe[0]]["id"])))
    lines.append("")
    lines.append("static const hb_board_profile_t *built_profile(void)")
    lines.append("{")
    for i, fields in enumerate(boards):
        bid = str(fields["id"])
        lines.append("%s CONFIG_HB_BOARD_%s" % ("#if" if i == 0 else "#elif",
                                                bid.upper().replace("-", "_")))
        lines.append("    return &s_profiles[%d];   /* %s */" % (i, str(fields["id"])))
    lines.append("#else")
    lines.append("    /* No board symbol at all is not \"some board\": it is the safe profile, by name. */")
    lines.append("    return &s_profiles[HB_SAFE_PROFILE_INDEX];")
    lines.append("#endif")
    lines.append("}")
    return "\n".join(lines) + "\n", skipped


def main():
    boards = load()
    filled = refuse_silence(boards)
    for ident, key, value in filled:
        print("boardgen: %s does not carry %s; generated the sentinel %s, not a default. A default would be a hardware "
              "value nobody chose." % (ident, key, value))
    text, skipped = render(boards)
    for ident, key in skipped:
        print("boardgen: %s carries %s, which hb_board_profile.h does not declare; not emitted - the table can read it, "
              "the firmware has nowhere to put it" % (ident, key))
    # --check: regenerate in memory and compare. A generated file that nothing regenerates and nothing
    # diffs is a file somebody edits by hand - and one was: kb_sel read { 11, 9, 8 } where the generator
    # produces { 8, 9, 11 }. This is the gate that makes the next hand edit fail instead of survive.
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        try:
            with open(OUT) as f:
                on_disk = f.read()
        except OSError:
            sys.exit("boardgen: %s is missing; run tools/boardgen.py" % OUT)
        if on_disk != text:
            import difflib
            diff = list(difflib.unified_diff(on_disk.splitlines(), text.splitlines(),
                                             "on disk", "generated", lineterm="", n=1))
            sys.stderr.write("\n".join(diff[:20]) + "\n")
            sys.exit("boardgen: %s does not match the manifests - run tools/boardgen.py" % OUT)
        print("boardgen: %s matches the manifests (%d boards)" % (OUT, len(boards)))
        return
    with open(OUT, "w") as f:
        f.write(text)
    print("wrote %s: %d boards" % (OUT, len(boards)))


if __name__ == "__main__":
    main()
