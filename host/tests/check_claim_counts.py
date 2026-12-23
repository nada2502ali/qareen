#!/usr/bin/env python3
"""Every surface that prints the register's counts prints all five of them.

N7 closed one of these: the console's `info` line printed four states, so the nine ABSENT rows were counted nowhere
and the four numbers did not add up to the register. It was fixed by adding the fifth bucket - and nothing read the
line afterwards, which means the same edit can drop it again silently. D27 was the same defect one surface over: the
generated claim-counts line in FEATURE-INVENTORY.md came from a second format string that never got the fifth state.

So this reads the three surfaces that print the register's arithmetic and requires each to carry the five decisions
the register has - proven, unproven, unverified, refused, absent - and, where the surface states a total, that total
to be the row count:

  * components/qareen/src/ui/screen_caps.c   hb_caps_counts_line(), the line the capability page draws;
  * components/qareen/src/core/hb_console_readonly.c   the console's `info` line;
  * components/qareen/src/net/hb_web_status.c   the JSON the web page reads, built in the file the handler
    calls and the host suite parses (the format lived in hb_web.c until the two unread keys got a reader).

What it does not cover, said here rather than implied: it reads the format strings and the calls that fill them, so
it sees which buckets a surface prints and not whether the picture or the JSON came out right. The frames gate holds
the page against what it drew, and the console's line is read by no frame at all - a console that printed five
correct words in the wrong order would pass here. It also cannot see a surface that stops printing the counts
altogether unless the surface is named below, which is why the list is checked in both directions: a named file that
no longer carries its counts fails here, rather than passing as a file with nothing to disagree with.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT") or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# Two five-word vocabularies, and a surface prints the one its subject has: the register's STATES are what a row's
# evidence supports, and its DECISIONS are what the page groups rows by. The page groups by decision, so its five are
# ABSENT, REFUSED, GATED, STUB, BUILT - and the console and the web page count states, so their five are the states.
STATES = ("PROVEN", "UNPROVEN", "UNVERIFIED", "REFUSED", "ABSENT")
DECISIONS = ("ABSENT", "REFUSED", "GATED", "STUB", "BUILT")


def read(rel):
    p = os.path.join(ROOT, rel)
    if not os.path.exists(p):
        print("check_claim_counts: %s is not in this tree (%s) - a surface this check names was not read" % (rel, p))
        return None
    return open(p, encoding="utf-8", errors="replace").read()


def check_screen_caps(src):
    """The capability page's line: five %d and five count_decision() calls, one per decision."""
    m = re.search(r"size_t hb_caps_counts_line\(char \*out, size_t n\)\s*\{(.*?)\n\}", src, re.S)
    if not m:
        return ["components/qareen/src/ui/screen_caps.c has no hb_caps_counts_line() body, so the page's line was "
                "not read"]
    body = m.group(1)
    fmt = re.search(r'snprintf\(out, n, "([^"]+)"', body)
    if not fmt:
        return ["components/qareen/src/ui/screen_caps.c: hb_caps_counts_line() has no snprintf format, so there is "
                "nothing to read the buckets from"]
    slots = re.findall(r"%d", fmt.group(1))
    counted = re.findall(r"count_decision\(HB_DEC_(\w+)\)", body)
    bad = []
    if len(slots) != len(DECISIONS):
        bad.append("components/qareen/src/ui/screen_caps.c: hb_caps_counts_line() writes %d number(s) (`%s`) and the "
                   "register has %d decisions" % (len(slots), fmt.group(1), len(DECISIONS)))
    if tuple(counted) != DECISIONS:
        bad.append("components/qareen/src/ui/screen_caps.c: hb_caps_counts_line() counts %s and the register's five "
                   "decisions are %s" % (", ".join(counted) or "nothing", ", ".join(DECISIONS)))
    return bad


def check_console(src):
    """The console's `info` line: five hb_claim_count_state() calls and the row count beside them."""
    m = re.search(r'printf\("claims     ([^"]+)"\s*,([^;]+)\);', src, re.S)
    if not m:
        return ["components/qareen/src/core/hb_console_readonly.c has no `claims` line in its info output, so the "
                "console's buckets were not read"]
    fmt, args = m.group(1), m.group(2)
    counted = re.findall(r"hb_claim_count_state\(HB_CAP_(\w+)\)", args)
    bad = []
    if len(re.findall(r"%u", fmt)) != len(STATES) + 1:   # the five buckets and the row count
        bad.append("components/qareen/src/core/hb_console_readonly.c: the claims line writes %d number(s) (`%s`) and "
                   "this check reads five states and a total" % (len(re.findall(r"%u", fmt)), fmt))
    if tuple(counted) != STATES:
        bad.append("components/qareen/src/core/hb_console_readonly.c: the claims line counts %s and the register's "
                   "five states are %s" % (", ".join(counted) or "nothing", ", ".join(STATES)))
    if "HB_CLAIM_COUNT" not in args:
        bad.append("components/qareen/src/core/hb_console_readonly.c: the claims line states no total, so a bucket "
                   "that stops being counted cannot show up as a sum that no longer matches")
    return bad


def check_web(src):
    """The web page's JSON: five named buckets and the row count."""
    m = re.search(r'\\"claims\\":\{(.*?)\}', src, re.S)
    if not m:
        return ["components/qareen/src/net/hb_web_status.c has no \"claims\" object in its status JSON, so the web "
                "page's buckets were not read"]
    keys = re.findall(r'\\"(\w+)\\":%u', m.group(1))
    want = tuple(s.lower() for s in STATES)
    bad = []
    if tuple(keys) != want + ("rows",):
        bad.append("components/qareen/src/net/hb_web_status.c: the claims object names %s and the register's five "
                   "states "
                   "plus the row count are %s" % (", ".join(keys) or "nothing", ", ".join(want + ("rows",))))
    return bad


def main():
    surfaces = [
        ("components/qareen/src/ui/screen_caps.c", check_screen_caps),
        ("components/qareen/src/core/hb_console_readonly.c", check_console),
        ("components/qareen/src/net/hb_web_status.c", check_web),
    ]
    bad, read_n = [], 0
    for rel, fn in surfaces:
        src = read(rel)
        if src is None:
            return 1
        read_n += 1
        bad.extend(fn(src))
    if bad:
        for b in bad:
            print("check_claim_counts: " + b)
        return 1
    print("check_claim_counts: %d surface(s) read, each printing all five of the buckets its subject has - the "
          "states (%s) in the console and the web page, the decisions (%s) on the capability page"
          % (read_n, ", ".join(STATES), ", ".join(DECISIONS)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
