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
# Q842: an item written as a bullet ("- **Item 75 - ...** State: open.") is invisible to HDR and to STATE, so it sits
# outside the header's count and outside the monotone order check - a hole an item can land in and be counted by
# nothing. Items 75, 76 and 77 were in it until 2026-12-13. This pattern makes the hole a failure instead: an item in
# that shape is named, and the selftest plants one to prove the rule can fire.
BULLET = re.compile(r"^-\s*\*\*Item\s+(\d+)\s*-\s", re.M)
STATE = re.compile(r"\*\*State:\*\* (closed|partly|open)")
HEADER = re.compile(r"^(\d+) items: (\d+) closed, (\d+) partly done, (\d+) open,", re.M)
# The commit the counts were taken at. The header said "at ced4346" while the count it described was taken two
# commits later, so the number was right and the stamp was not - an instrument not reading the thing it measures.
STAMP = re.compile(r"counted from the \*\*State:\*\* line on each item below, at ([0-9a-f]{7,40})")

def stamp_problem(text, states):
    """The stamped commit's queue must carry the same State: lines as this file.

    The stamp says where the counts came from. If a row moved after the stamp was written, the stamp names a queue
    with a different set of states and the header is describing a tree that no longer exists. Returns a problem
    sentence, or None. An archive with no git has no commits to ask, and says so rather than passing quietly.
    """
    import subprocess
    m = STAMP.search(text)
    if not m:
        return ("problem", "the header names no commit the counts were taken at - add 'counted from the "
                           "**State:** line on each item below, at <commit>.'")
    stamp = m.group(1)
    try:
        out = subprocess.run(["git", "-C", str(ROOT), "show", "%s:docs/PLAN/QUEUE.md" % stamp],
                             capture_output=True, text=True, timeout=20)
    except (OSError, subprocess.SubprocessError):
        return ("skip", "no .git to ask, the stamp was not checked")
    if out.returncode != 0:
        err = out.stderr.strip().splitlines()[-1] if out.stderr.strip() else "git show failed"
        if "not a git repository" in err or "not a git repo" in err:
            # An extracted archive: no commits to compare against. Said out loud and counted, because a check that
            # quietly does less than its name says is how the stamp drifted in the first place.
            return ("skip", "no .git to ask, the stamp was not checked")
        return ("problem", "the header's stamp %s does not name a commit this repository has (%s)" % (stamp, err))
    theirs = STATE.findall(out.stdout)
    if not theirs:
        return ("problem", "the queue at the stamped commit %s has no items - the stamp names the wrong file" % stamp)
    if (len(theirs), theirs.count("closed"), theirs.count("partly"), theirs.count("open")) != states:
        return ("problem",
                "the header says the counts were taken at %s, but the queue there has %d items: %d closed, %d partly "
                "done, %d open. Bump the stamp to the commit the counts are true at"
                % ((stamp,) + (len(theirs), theirs.count("closed"), theirs.count("partly"), theirs.count("open"))))
    return ("ok", None)


def check(text, stamp_check=True):
    """(problems, skipped, (items, closed, partly, open)) for a queue document."""
    lines = text.split("\n")
    heads = [(i, HDR.match(l)) for i, l in enumerate(lines) if HDR.match(l)]
    if not heads:
        return ["no items found - the item heading shape changed"], 0, (0, 0, 0, 0)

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

    for m in BULLET.finditer(text):
        problems.append("item %s is written in the added-items shape, which the counters and the order check do not "
                        "read - write it as '**%s. ...** **State:** ...' in the numbered list" % (m.group(1), m.group(1)))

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

    skipped = 0
    if stamp_check:
        kind, sp = stamp_problem(text, (len(states), closed, partly, open_))
        if kind == "problem":
            problems.append(sp)
        elif kind == "skip":
            skipped += 1
            print("check_queue: skipped: %s" % sp)
    return problems, skipped, (len(states), closed, partly, open_)


def selftest():
    """Both directions: a clean numbered queue passes, and a planted bullet item fails and is named."""
    head = ("# q\n\n1 items: 1 closed, 0 partly done, 0 open, counted from the **State:** line on each item below, "
            "at deadbeef.\n\n**1. A thing.** `tree` **State:** closed @ deadbeef.\n")
    planted = head + "\n- **Item 2 - a planted bullet.** State: open.\n"
    clean, _, _ = check(head, stamp_check=False)
    bad, _, _ = check(planted, stamp_check=False)
    fails = []
    if clean:
        fails.append("a clean numbered queue reported %d problem(s): %s" % (len(clean), clean[0]))
    if not any("added-items shape" in p and "item 2" in p for p in bad):
        fails.append("a planted bullet item was not reported and named")
    for f in fails:
        print("check_queue selftest: FAIL - " + f)
        return 1
    print("check_queue selftest: 2 cases - the numbered queue clean, the planted bullet named")
    return 0


def main():
    if "--selftest" in sys.argv[1:]:
        return selftest()
    text = QUEUE.read_text()
    problems, skipped, counts = check(text)
    n, closed, partly, open_ = counts
    if problems:
        print("check_queue: the queue's own accounting does not hold:")
        for p in problems:
            print("  " + p)
        return 1
    print("check_queue: %d items, %d closed, %d partly done, %d open - the header matches the item lines, "
          "%d skipped" % (n, closed, partly, open_, skipped))
    return 0

if __name__ == "__main__":
    sys.exit(main())
