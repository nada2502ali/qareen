#!/usr/bin/env python3
"""Q3: a reader of the chain state reloads it, and a case change drops the loaded copy.

hb_evidence.c caches the chain in s_chain and reloads it through chain_load(), which returns early
once s_chain_loaded is set. Two things therefore have to stay true:

  1. every function that reads s_chain and does not own it calls chain_load() first, so it cannot
     read whatever the last writer left behind; and
  2. hb_evidence_case_begin() clears s_chain_loaded, so the next reader reloads the new case
     instead of reading the previous case's chain.

The owners (chain_load, chain_save, the case begin and its restore path) write the state and are
excluded. A run that finds fewer than three reader sites is a failure, not a pass: it means the
parse broke, not that the tree is clean.

Exit 0 when both facts hold, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/core/hb_evidence.c")
OWNERS = {"chain_load", "chain_save", "case_begin_restore", "hb_evidence_case_begin"}


def spans(lines):
    starts = []
    for i, ln in enumerate(lines):
        if re.match(r"^(static\s+)?[a-z_][\w \*]*\s+\**\w+\s*\(", ln) and not ln.rstrip().endswith(";"):
            starts.append(i)
    out = []
    for n, i in enumerate(starts):
        end = starts[n + 1] if n + 1 < len(starts) else len(lines)
        name = re.search(r"(\w+)\s*\(", lines[i]).group(1)
        out.append((name, i, end))
    return out


def main():
    if not os.path.exists(SRC):
        print("check_chain_reload: no %s (set QAREEN_ROOT)" % SRC)
        return 1
    lines = open(SRC, encoding="utf-8", errors="replace").read().splitlines()
    readers, fails = 0, 0
    for name, start, end in spans(lines):
        body = lines[start:end]
        if not any(re.search(r"\bs_chain\b", l) for l in body):
            continue
        if name in OWNERS:
            continue
        readers += 1
        if not any("chain_load()" in l for l in body):
            print("%s() at hb_evidence.c:%d reads s_chain without calling chain_load() - it can read "
                  "the previous case's chain" % (name, start + 1))
            fails += 1
        else:
            print("%s() at hb_evidence.c:%d reloads before it reads" % (name, start + 1))
    if readers < 3:
        print("check_chain_reload: %d reader(s) found - the parse did not find the readers, so "
              "nothing was measured" % readers)
        return 1
    begin = [s for s in spans(lines) if s[0] == "hb_evidence_case_begin"]
    if not begin:
        print("check_chain_reload: hb_evidence_case_begin() not found - nothing was measured")
        return 1
    name, start, end = begin[0]
    if not any("s_chain_loaded = false" in l for l in lines[start:end]):
        print("hb_evidence_case_begin() at hb_evidence.c:%d does not clear s_chain_loaded - the next "
              "reader keeps the previous case's chain" % (start + 1))
        fails += 1
    else:
        print("hb_evidence_case_begin() at hb_evidence.c:%d clears s_chain_loaded" % (start + 1))
    print("check_chain_reload: %d reader site(s), %d failing" % (readers, fails))
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
