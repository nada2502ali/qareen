#!/usr/bin/env python3
"""Q2 closed: the chain count is a precondition of the write, not a consequence of it.

hb_evidence.c keeps a count of the chain's records outside the card, and the rollback comparison
is `n < hw`, so a count that is too low never fires. The order is therefore the whole fix:

  1. case_hw_raise(s_chain.count + 1) comes BEFORE hb_chain_append(&s_chain, ...), and
  2. its result is read and a failure refuses the write, and
  3. a failed append puts the count back with case_hw_set(s_chain.count).

This checker reads hb_evidence.c and requires all three at every append site. An empty set is a
failure, not a pass: a tree with no append site is a tree this check cannot vouch for.

Exit 0 when every site holds, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/core/hb_evidence.c")

APPEND = "hb_chain_append(&s_chain"
RAISE = "case_hw_raise("
RESTORE = "case_hw_set(s_chain.count)"


def main():
    if not os.path.exists(SRC):
        print("check_count_raise: no %s (set QAREEN_ROOT)" % SRC)
        return 1
    lines = open(SRC, encoding="utf-8", errors="replace").read().splitlines()
    sites, fails = 0, 0
    for i, ln in enumerate(lines):
        if APPEND not in ln or ln.lstrip().startswith("*") or ln.lstrip().startswith("//"):
            continue
        sites += 1
        where = "hb_evidence.c:%d" % (i + 1)
        # 1 and 2: a checked raise before the append
        raise_idx = None
        for j in range(i - 1, max(-1, i - 80), -1):
            if RAISE in lines[j] and not lines[j].lstrip().startswith("*"):
                raise_idx = j
                break
        if raise_idx is None:
            print("%s: the append has no case_hw_raise() before it - the count is a consequence "
                  "of the write again" % where)
            fails += 1
            continue
        raise_line = lines[raise_idx]
        m = re.search(r"=\s*case_hw_raise\(", raise_line)
        if not m:
            print("%s: the raise at hb_evidence.c:%d has its result discarded - a failed raise "
                  "would leave the record written and the count not raised" % (where, raise_idx + 1))
            fails += 1
            continue
        checked = False
        for k in range(raise_idx + 1, min(len(lines), raise_idx + 10)):
            if "!= HB_OK" in lines[k] and "return" in "".join(lines[k:k + 4]):
                checked = True
                break
        if not checked:
            print("%s: the raise at hb_evidence.c:%d is not tested - a failure does not refuse "
                  "the write" % (where, raise_idx + 1))
            fails += 1
            continue
        # 3: a failed append restores the count
        restored = False
        for k in range(i + 1, min(len(lines), i + 14)):
            if RESTORE in lines[k]:
                restored = True
                break
        if not restored:
            print("%s: a failed append does not put the count back - the next write raises from a "
                  "count the chain does not have" % where)
            fails += 1
            continue
        print("%s: raise at hb_evidence.c:%d before the append, its failure refuses the write, a "
              "failed append restores the count" % (where, raise_idx + 1))
    if sites == 0:
        print("check_count_raise: no append site found in hb_evidence.c - nothing was measured")
        return 1
    print("check_count_raise: %d append site(s), %d holding, %d failing"
          % (sites, sites - fails, fails))
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
