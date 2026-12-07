#!/usr/bin/env python3
"""No two HB_ERR_* values may share a number.

Q198: HB_ERR_ALREADY_RECORDED (-31) collided with HB_ERR_CAP_HASH (-31), CAP_FORMAT (-30)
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

DEF = re.compile(r"#\s*define\s+(HB_ERR_[A-Z0-9_]+)\s+\(?\s*(-\d+)\s*\)?")
ENUM = re.compile(r"\b(HB_ERR_[A-Z0-9_]+)\s*=\s*(-\d+)")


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


def main():
    seen = codes()
    bad = {v: rows for v, rows in seen.items() if len(rows) > 1}
    if bad:
        print("check_codes: HB_ERR_* values that mean more than one thing:")
        for v in sorted(bad):
            names = ", ".join("%s (%s)" % (n, f) for n, f in bad[v])
            print("  %d: %s" % (v, names))
        return 1
    print("check_codes: %d HB_ERR_* values, all distinct" % len(seen))
    return 0


if __name__ == "__main__":
    sys.exit(main())
