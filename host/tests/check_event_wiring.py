#!/usr/bin/env python3
"""check_event_wiring - every event the device publishes has somebody listening.

Q477. hb_event.c keeps a subscriber table, a queue and a dispatch task, and the product publishes nine events
into it. Nothing in components/ ever calls hb_event_subscribe(), so every one of those publishes is handed to a
dispatcher that wakes, finds no subscriber for the type, and drops the event on the floor. Two screens then print
"Events dropped 0 of N" as if it were a health figure (screen_settings.c:280-282, app_monitor.c:61-62), and the
figure is true and meaningless: nothing was ever delivered, so nothing could be dropped.

The rule this check enforces: an event type published in the product must have at least one subscriber in the
product. A type published to nobody is a wire to nowhere - wire it or delete it, and do not let the panel report
its counters as health.

Two directions, both needed:
  * a published type with no subscriber is a finding (the wire goes nowhere);
  * a scan that finds no publish site at all is a failure, not a pass - an empty set means the pattern moved or
    the tree is not the one that was meant, and either way this check has measured nothing.

Exit 0 only when every published type is subscribed.
"""
import os
import re
import sys

ROOT = (os.environ.get("QAREEN_ROOT")
        or (sys.argv[1] if len(sys.argv) > 1 else "")
        or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SCAN = ["components/qareen/src"]

PUB = re.compile(r"hb_event_publish_simple\s*\(\s*(HB_EV_[A-Z0-9_]+)")
SUB = re.compile(r"hb_event_subscribe\s*\(\s*(HB_EV_[A-Z0-9_]+)")


def walk():
    for rel in SCAN:
        base = os.path.join(ROOT, rel)
        for dirpath, _dirs, files in os.walk(base):
            for fn in sorted(files):
                if fn.endswith(".c"):
                    yield os.path.join(dirpath, fn)


def main():
    if not os.path.isdir(ROOT):
        print("NOT RUN: no tree at %s" % ROOT)
        return 2
    pubs = {}
    subs = set()
    for path in walk():
        relpath = os.path.relpath(path, ROOT)
        with open(path, encoding="utf-8", errors="replace") as fh:
            for i, line in enumerate(fh, 1):
                for m in PUB.finditer(line):
                    pubs.setdefault(m.group(1), []).append("%s:%d" % (relpath, i))
                for m in SUB.finditer(line):
                    subs.add(m.group(1))
    if not pubs:
        print("FAIL: no hb_event_publish_simple site found in %s - this check measured nothing" % ", ".join(SCAN))
        return 1
    unwired = sorted(t for t in pubs if t not in subs)
    for t in unwired:
        for site in pubs[t]:
            print("  FAIL %s published at %s and no hb_event_subscribe(%s) exists anywhere in the product"
                  % (t, site, t))
    total = sum(len(v) for v in pubs.values())
    print("check_event_wiring: %d publish site(s) over %d type(s), %d subscribed type(s), %d unwired, %d failing"
          % (total, len(pubs), len(subs), len(unwired), len(unwired)))
    return 1 if unwired else 0


if __name__ == "__main__":
    sys.exit(main())
