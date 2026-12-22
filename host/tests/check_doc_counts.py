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

# D28: the README states the register's five counts, and nothing read them - so the sentence said "30 capability rows:
# 0 proven, 21 unproven, 9 refused" one commit after the register had 32, 23, 0, 0 and 9. A number nobody checks is a
# number that rots, and this one had rotted twice. The README's five must equal the generated table's five, and the
# parts must equal the total on both sides: the table is generated from the register by the render, so it is the
# register's own arithmetic, and the README is the copy that has to agree with it.
README = os.path.join(ROOT, "README.md")
CLAIMS = os.path.join(DOCS, "CLAIMS.md")
README_COUNTS = re.compile(r"register has (\d+) capability rows: (\d+) proven, (\d+) unproven, "
                           r"(\d+) unverified, (\d+) refused, (\d+) absent")
CLAIMS_COUNTS = re.compile(r"^(\d+) claims: (\d+) proven, (\d+) unproven, (\d+) unverified, "
                           r"(\d+) refused, (\d+) absent", re.M)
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

# The register's counts, README against the generated table.
register = []
try:
    readme_text = open(README, encoding="utf-8", errors="replace").read()
    claims_text = open(CLAIMS, encoding="utf-8", errors="replace").read()
except OSError as e:
    print("check_doc_counts: cannot read the register's counts: %s" % e)
    sys.exit(1)
rm = README_COUNTS.search(readme_text)
cm = CLAIMS_COUNTS.search(claims_text)
if rm is None:
    print("check_doc_counts: README.md no longer carries the register's counts in the shape this check reads "
          "('The register has N capability rows: ...'). A sentence this check cannot find is a sentence nothing "
          "holds to the register.")
    sys.exit(1)
if cm is None:
    print("check_doc_counts: docs/CLAIMS.md has no counts line - the generated table is the register's arithmetic, "
          "and without it there is nothing for the README to agree with")
    sys.exit(1)
readme_nums = tuple(int(x) for x in rm.groups())
claims_nums = tuple(int(x) for x in cm.groups())
if readme_nums != claims_nums:
    register.append("README.md says %d capability rows (%d proven, %d unproven, %d unverified, %d refused, %d absent) "
                    "and docs/CLAIMS.md says %d claims (%d proven, %d unproven, %d unverified, %d refused, %d absent)"
                    % (readme_nums + claims_nums))
for label, nums in (("README.md", readme_nums), ("docs/CLAIMS.md", claims_nums)):
    if sum(nums[1:]) != nums[0]:
        register.append("%s's five parts add to %d and it states %d" % (label, sum(nums[1:]), nums[0]))
if register:
    for r in register:
        print("check_doc_counts: " + r)
    sys.exit(1)
for b in bad:
    print("check_doc_counts: a document quotes a suite's count: " + b)
if bad:
    print("check_doc_counts: %d quoted count(s) in %d document(s) - the runner prints the number, and a page that "
          "copies it rots (Q312 closed)" % (len(bad), scanned))
    sys.exit(1)
print("check_doc_counts: %d document(s), none quotes a suite's count; the README's register counts equal the "
      "generated table's (%d rows, parts adding to the total)" % (scanned, readme_nums[0]))
