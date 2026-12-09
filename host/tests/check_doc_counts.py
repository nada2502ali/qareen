#!/usr/bin/env python3
"""Q312 closed: a design document quoted a suite's check count as if it were current, and two of the three figures
in docs/AUTH/scope-token.md no longer matched the tree.

What this reads, and what it would be fooled by (method rule 8). It reads every Markdown file under docs/ except
three sets, as text, and looks for "<number> checks" - the shape a suite prints. It cannot tell a number that is
being quoted as history from one quoted as current, which is exactly why the rule is "do not quote it here at
all": the runner prints the number, and a document that copies it rots the day the suite grows. It would be fooled
by a count written as "107 assertions" or "one hundred and seven checks", and by a suite that renames its line; the
answer is the same as for any spelling - the count belongs to the runner, not to a page.

The three sets it does not read, and why each is not a copy of a current number:
  * docs/AUDIT/ - the audit's own record, which keeps the wording it had when the row was written (method rule 6);
  * docs/DECISIONS.md and docs/REGISTER.md - a decision log and the generated register, both of which report what a
    run printed at a named commit, which is a measurement with a date on it, not a claim about today;
  * docs/PLAN/ - working notes and review records, the same kind of dated measurement;
  * docs/GATES.md - the gate table, whose quoted runner lines are the subject of their own open row, and which is
    generated rather than written.

Exit 0 when no document outside those sets quotes a count, 1 when one does. An empty scan of documents is a
failure: a run that found no page has measured nothing.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs")
SKIP_FILES = {"DECISIONS.md", "REGISTER.md", "GATES.md"}
SKIP_DIRS = {"AUDIT", "PLAN"}

if not os.path.isdir(DOCS):
    print("NOT RUN: %s is not in this tree" % DOCS)
    sys.exit(2)

COUNT = re.compile(r"\b\d+\s+(?:host\s+)?checks\b")
bad, scanned = [], 0
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
    for fn in sorted(filenames):
        if not fn.endswith(".md") or fn in SKIP_FILES:
            continue
        p = os.path.join(dirpath, fn)
        scanned += 1
        for i, ln in enumerate(open(p, encoding="utf-8", errors="replace").read().splitlines(), 1):
            if COUNT.search(ln):
                bad.append("%s:%d %s" % (os.path.relpath(p, ROOT), i, ln.strip()[:110]))

if scanned == 0:
    print("check_doc_counts: no documents scanned - nothing was measured")
    sys.exit(1)
for b in bad:
    print("check_doc_counts: a document quotes a suite's count: " + b)
if bad:
    print("check_doc_counts: %d quoted count(s) in %d document(s) - the runner prints the number, and a page that "
          "copies it rots (Q312 closed)" % (len(bad), scanned))
    sys.exit(1)
print("check_doc_counts: %d document(s), none quotes a suite's count" % scanned)
