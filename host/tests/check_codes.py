#!/usr/bin/env python3
"""No two HB_ERR_* values may share a number.

Q198 closed: HB_ERR_ALREADY_RECORDED (-31) collided with HB_ERR_CAP_HASH (-31), CAP_FORMAT (-30)
with CHAIN_ROLLBACK (-30), and CRYPTO (-28) with CHAIN_UNLISTED (-28). The two outcomes an
evidence device must never confuse - "these bytes are not what they claim" and "this record
already exists" - were the same integer. They travelled through different callers, so nothing
failed; the moment anything maps a code to a sentence, it does.

The check reads the declarations themselves: every `#define HB_ERR_X (-N)` and every enum
member `HB_ERR_X = -N` under components/qareen and main. It is a text read rather than the
preprocessor's view, and that is a limitation worth stating: a value computed from another
macro would slip past it. It is still the check that would have caught all three, and it runs
in the test gate so a new code cannot land without it.
"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
DIRS = [ROOT / "components" / "qareen", ROOT / "main"]

DEF = re.compile(r"#\s*define\s+(HB_ERR[A-Z0-9_]*)\s+\(?\s*(-\d+)\s*\)?")
ENUM = re.compile(r"\b(HB_ERR[A-Z0-9_]*)\s*=\s*(-\d+)")
# HB_ERR on its own is a code too (-1), and a pattern that required HB_ERR_ after the prefix
# did not see it: the one value every caller checks for was the one value this check could not.
# Any HB_ERR declaration the two patterns above cannot read. A value computed from another
# macro would otherwise be invisible to this check, which is the limit named in the docstring;
# this turns that limit into a refusal instead of a silence.
ANY_DEF = re.compile(r"#\s*define\s+(HB_ERR[A-Z0-9_]*)\b(.*)")
ANY_ENUM = re.compile(r"\b(HB_ERR[A-Z0-9_]*)\s*=\s*([^,}\n]+)")
LITERAL = re.compile(r"^\s*\(?\s*-\d+\s*\)?\s*(?://.*|/\*.*)?$")


def unreadable():
    """Declarations that carry an HB_ERR_ name but a value these patterns cannot read."""
    out = []
    for d in DIRS:
        for p in sorted(d.rglob("*.h")):
            if "lvgl" in p.parts:
                continue
            text = p.read_text(errors="replace")
            for m in ANY_DEF.finditer(text):
                if not LITERAL.match(m.group(2)):
                    out.append((m.group(1), str(p.relative_to(ROOT)), m.group(2).strip()))
            for m in ANY_ENUM.finditer(text):
                if not LITERAL.match(m.group(2)):
                    out.append((m.group(1), str(p.relative_to(ROOT)), m.group(2).strip()))
    return out


def codes():
    seen = {}
    for d in DIRS:
        for p in sorted(d.rglob("*.h")):
            if "lvgl" in p.parts:
                continue
            text = p.read_text(errors="replace")
            for rx in (DEF, ENUM):
                for m in rx.finditer(text):
                    seen.setdefault(int(m.group(2)), []).append(
                        (m.group(1), str(p.relative_to(ROOT))))
    return seen


NAMES_FN = re.compile(r"hb_result_name\s*\(hb_result_t\s+\w+\)\s*\{(.*?)\n\}", re.S)
CASE = re.compile(r"case\s+(HB_[A-Z0-9_]+)\s*:")
ENUM_T = re.compile(r"typedef\s+enum\s*\{(.*?)\}\s*hb_result_t\s*;", re.S)
ENUM_M = re.compile(r"\b(HB_[A-Z0-9_]+)\s*=")


def unnamed():
    """Q202 closed: every code in hb_result_t must have a sentence in hb_result_name.

    A switch with a default answers "unrecognised code" for a code nobody named, and nothing
    goes red. That silence is acceptable only while it cannot outlive the commit, so the
    completeness of the table is a gate rather than a habit.
    """
    types = (ROOT / "components" / "qareen" / "src" / "core" / "hb_types.h").read_text(errors="replace")
    et = ENUM_T.search(types)
    fn = NAMES_FN.search(types)
    if not et or not fn:
        return ["hb_result_t or hb_result_name not found in hb_types.h"], []
    codes = set(ENUM_M.findall(et.group(1)))
    named = set(CASE.findall(fn.group(1)))
    return sorted(codes - named), sorted(named - codes)




def console_arms():
    """Q230: a chain code with a sentence in hb_result_name and no arm in the console's verdict chain
    prints the default, so the line says CHAIN BROKEN and the reason beside it says "opened and could
    not be read" - a verdict contradicting its own reason, which is Q214 closed's defect one pass later. The
    console is the surface an operator reads, and every chain code has to have an arm in it."""
    con = ROOT / "components" / "qareen" / "src" / "core" / "hb_console.c"
    arms = set(re.findall(r"vr\s*==\s*(HB_ERR_[A-Z0-9_]+)", con.read_text(errors="replace")))
    need = set()
    types = ROOT / "components" / "qareen" / "src" / "core" / "hb_types.h"
    for m in re.finditer(r"\b(HB_ERR_CHAIN_[A-Z0-9_]+|HB_ERR_NO_RECORDS|HB_ERR_IMAGE_HASH)\s*=",
                         types.read_text(errors="replace")):
        need.add(m.group(1))
    # HB_ERR_CHAIN_BROKEN is the default arm's own sentence: a code that needs no arm because the
    # fall-through says exactly what it means. Every other code has to be named.
    need.discard("HB_ERR_CHAIN_BROKEN")
    return need - arms


def main():
    blind = unreadable()
    if blind:
        print("check_codes: HB_ERR_* declarations whose value this check cannot read:")
        for n, f, v in blind:
            print("  %s (%s): %s" % (n, f, v))
        print("  A value computed from another macro is not checked by a text read. Write it as")
        print("  a plain negative literal, or teach this check to follow the macro.")
        return 1
    seen = codes()
    bad = {v: rows for v, rows in seen.items() if len(rows) > 1}
    if bad:
        print("check_codes: HB_ERR_* values that mean more than one thing:")
        for v in sorted(bad):
            names = ", ".join("%s (%s)" % (n, f) for n, f in bad[v])
            print("  %d: %s" % (v, names))
        return 1
    missing, extra = unnamed()
    if missing or extra:
        if missing:
            print("check_codes: codes in hb_result_t with no sentence in hb_result_name:")
            for n in missing:
                print("  %s" % n)
        if extra:
            print("check_codes: sentences for codes that are not in hb_result_t:")
            for n in extra:
                print("  %s" % n)
        return 1
    noarm = console_arms()
    if noarm:
        print("check_codes: chain codes with no console verdict arm (the console prints the default):")
        for n in sorted(noarm):
            print("  %s" % n)
        return 1
    print("check_codes: %d HB_ERR_* values, all distinct; hb_result_name names every code, and the "
          "console has an arm for every chain code"
          % len(seen))
    return 0


if __name__ == "__main__":
    sys.exit(main())
