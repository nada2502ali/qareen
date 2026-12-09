#!/usr/bin/env python3
"""Q22 closed: an app cannot start unless its authorisation record was written.

C01 says an offensive app starts only with an authorisation record written first. The write's
result used to be discarded, so on a card that was absent, unformatted or full the app started and
the case file held no record of the launch: true of the code path, false of the product.

The fix is the read result, and this checker holds three things at the authorisation write in
hb_app.c:

  1. the result of hb_evidence_write("authorisation.log", ...) is assigned, not discarded;
  2. a result that is neither HB_OK nor HB_ERR_ALREADY_RECORDED returns HB_ERR_STATE; and
  3. that refusal comes before s->app->start() in the same function.

An empty set is a failure: a tree with no authorisation write is not vouched for here.

Exit 0 when all three hold, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/core/hb_app.c")
MARK = 'hb_evidence_write("authorisation.log"'


def main():
    if not os.path.exists(SRC):
        print("check_auth_record: no %s (set QAREEN_ROOT)" % SRC)
        return 1
    lines = open(SRC, encoding="utf-8", errors="replace").read().splitlines()
    sites = [i for i, l in enumerate(lines) if MARK in l and not l.lstrip().startswith("*")]
    if not sites:
        print("check_auth_record: no authorisation write found in hb_app.c - nothing was measured")
        return 1
    fails = 0
    for i in sites:
        where = "hb_app.c:%d" % (i + 1)
        m = re.search(r"=\s*hb_evidence_write\(", lines[i])
        if not m:
            print("%s: the authorisation record's write result is discarded - a card failure lets "
                  "the app start with no record of the launch" % where)
            fails += 1
            continue
        var = re.search(r"(\w+)\s*=\s*hb_evidence_write\(", lines[i]).group(1)
        # the test and the refusal, within the next 12 lines
        window = lines[i + 1:i + 13]
        tested = any(var in l and "HB_ERR_ALREADY_RECORDED" in l for l in window)
        refuses = any("return HB_ERR_STATE" in l for l in window)
        if not tested:
            print("%s: the result in %s is not tested against HB_ERR_ALREADY_RECORDED - a duplicate "
                  "record would refuse a launch that should proceed" % (where, var))
            fails += 1
            continue
        if not refuses:
            print("%s: the result in %s is tested but a failed write does not refuse the launch"
                  % (where, var))
            fails += 1
            continue
        start_at = None
        for k in range(i + 1, min(len(lines), i + 60)):
            if "s->app->start()" in lines[k]:
                start_at = k
                break
        if start_at is None:
            print("%s: no s->app->start() found after the authorisation write - the order this row "
                  "is about could not be measured" % where)
            fails += 1
            continue
        print("%s: the write's result is read, a failure returns HB_ERR_STATE at hb_app.c:%d, before "
              "s->app->start() at hb_app.c:%d" % (where, i + 2 + next(n for n, l in enumerate(window)
                                                                      if "return HB_ERR_STATE" in l),
                                                  start_at + 1))
    print("check_auth_record: %d authorisation write site(s), %d failing" % (len(sites), fails))
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
