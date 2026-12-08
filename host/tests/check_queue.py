#!/usr/bin/env python3
"""Q358: the queue has to be countable one way, from its own lines.

Three defects made the document's own total wrong: item numbers that are not monotone (11a after 12, 31 between 18
and 19), two phrasings of the done marker so a search for one missed the other, and an item that had landed with no
marker at all - so the only available total was wrong in the direction that flatters us.

The fix is this file: every item carries **State:** closed @ <commit> | partly - <what half> | open, the blocks are
in monotone order, and there is no exception phrasing - a closed item names its commit or it fails, because an
exception with a phrasing is a door and an exception with an address is a decision (5a's commit was found in the log
and named, so there is no exception left at all), and the header's counts are recomputed here and compared. Same shape as the register's header and
as the authority table's static assert - a count that is written by hand is a count that drifts.
"""
import re, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
QUEUE = ROOT / "docs/PLAN/QUEUE.md"
HDR = re.compile(r"^\*\*(\d+)([a-z]?)\.", re.M)
STATE = re.compile(r"\*\*State:\*\* (closed|partly|open)")
HEADER = re.compile(r"^(\d+) items: (\d+) closed, (\d+) partly done, (\d+) open,", re.M)

def main():
    text = QUEUE.read_text()
    lines = text.split("\n")
    heads = [(i, HDR.match(l)) for i, l in enumerate(lines) if HDR.match(l)]
    if not heads:
        print("check_queue: no items found - the item heading shape changed")
        return 1

    keys, problems = [], []
    for n, (i, m) in enumerate(heads):
        end = heads[n + 1][0] if n + 1 < len(heads) else len(lines)
        block = "\n".join(lines[i:end])
        st = STATE.search(block.split("\n")[0])
        if not st:
            problems.append("item %s%s has no **State:** on its line" % (m.group(1), m.group(2)))
        else:
            if st.group(1) == "closed" and not re.search(r"closed @ [0-9a-f]{7,}", block.split("\n")[0]):
                problems.append("item %s%s is closed without a commit" % (m.group(1), m.group(2)))
        keys.append((int(m.group(1)), m.group(2)))

    for a, b in zip(keys, keys[1:]):
        if b < a:
            problems.append("item %d%s comes after %d%s - the order must be monotone" % (b[0], b[1], a[0], a[1]))

    states = STATE.findall(text)
    # Q439: an empty set is a failure. With no items parsed the counts are all zero and only a header that
    # also said zero would pass - which is a document with no work in it, not a queue.
    if not states:
        problems.append("no queue items parsed - the item format changed and this gate is auditing nothing")
    closed, partly, open_ = states.count("closed"), states.count("partly"), states.count("open")
    m = HEADER.search(text)
    if not m:
        problems.append("the header line 'N items: X closed, Y partly done, Z open,' is missing")
    else:
        want = (len(states), closed, partly, open_)
        got = tuple(int(g) for g in m.groups())
        if want != got:
            problems.append("the header says %s, the items say %s" % (got, want))

    if problems:
        print("check_queue: the queue's own accounting does not hold:")
        for p in problems:
            print("  " + p)
        return 1
    print("check_queue: %d items, %d closed, %d partly done, %d open - the header matches the item lines"
          % (len(states), closed, partly, open_))
    return 0

if __name__ == "__main__":
    sys.exit(main())
