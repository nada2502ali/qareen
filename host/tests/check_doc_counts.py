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
    # N10: this message said "README.md no longer carries the register's counts" and named the shape in prose, so
    # check_absence_names read it as an absence claim with nothing to look at - correctly, because "README.md" is a
    # name and not a path, and the pattern it searched for was a sentence rather than the expression. The message now
    # prints both, so a reader can run the test themselves instead of trusting this one.
    print("check_doc_counts: %s does not match the shape this check reads: %r"
          % (README, README_COUNTS.pattern))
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
# D36: site/index.html is the page a visitor reads, and it carried "30 claims: 0 proven, 21 unproven, 9 refused" -
# three states and four numbers, every one of them stale - while this check walked docs/ and never opened site/. A
# number that is only checked where it happens to live is a number that rots where nobody looks, so the pages are read
# here too. site/notes/ is left out for the reason docs/PLAN is: a release note is a measurement with a date on it.
SITE = os.path.join(ROOT, "site")
SITE_COUNTS = re.compile(r"(\d+) claims: (\d+) proven, (\d+) unproven, (\d+) unverified, "
                         r"(\d+) refused, (\d+) absent")
site_pages, site_bad = 0, []
if not os.path.isdir(SITE):
    site_bad.append("site/ is not in this tree (%s), so the page a visitor reads was not read" % SITE)
else:
    for fn in sorted(os.listdir(SITE)):
        if not fn.endswith(".html"):
            continue
        p = os.path.join(SITE, fn)
        site_pages += 1
        raw = open(p, encoding="utf-8", errors="replace").read()
        for i, ln in enumerate(raw.splitlines(), 1):
            if COUNT.search(ln):
                site_bad.append("%s:%d quotes a suite's count: %s" % (os.path.relpath(p, ROOT), i, ln.strip()[:110]))
        if fn != "index.html":
            continue
        flat = re.sub(r"\s+", " ", raw)
        sm = SITE_COUNTS.search(flat)
        if sm is None:
            site_bad.append("%s does not match the register's counts shape: %r"
                            % (p, SITE_COUNTS.pattern))
            continue
        nums = tuple(int(x) for x in sm.groups())
        if nums != claims_nums:
            site_bad.append("%s says %d claims (%d proven, %d unproven, %d unverified, %d refused, %d absent) and "
                            "docs/CLAIMS.md says %d claims (%d proven, %d unproven, %d unverified, %d refused, %d absent)"
                            % ((p,) + nums + claims_nums))
        if sum(nums[1:]) != nums[0]:
            site_bad.append("%s's five parts add to %d and it states %d" % (p, sum(nums[1:]), nums[0]))

# D37: docs/LAYOUT.md section 7 described the capability page as three counts and three sections while the page drew
# five of each with NOT PRESENT first - and no frame caught it, because the renderer builds its expectation from
# hb_caps_counts_line() rather than from a literal, so both sides of that comparison read the function. The document
# was the only copy left that could drift, so it is read against the function: the quoted count line must be the
# function's own format string, and the section order must be the order the builder draws them in.
LAYOUT = os.path.join(DOCS, "LAYOUT.md")
CAPS_SRC = os.path.join(ROOT, "components", "qareen", "src", "ui", "screen_caps.c")
WORD_NUM = {"one": 1, "two": 2, "three": 3, "four": 4, "five": 5, "six": 6, "seven": 7}
layout_bad, drawn = [], []
if not os.path.exists(LAYOUT) or not os.path.exists(CAPS_SRC):
    layout_bad.append("the capability page's document or its source is not in this tree (%s, %s) - nothing was "
                      "compared, which is not a pass" % (LAYOUT, CAPS_SRC))
else:
    src = open(CAPS_SRC, encoding="utf-8", errors="replace").read()
    fmt_m = re.search(r'snprintf\(out, n, "([^"]+)"', src)
    sec_names = dict(re.findall(r'static const char \*const (SEC_\w+) = "([^"]+)";', src))
    # The list builder only: the detail page draws its own two headings (WHAT IT NEEDS, WHY) and a read that ran to
    # the end of the file would count seven and report the document wrong for being right about the list.
    build_at = src.find("void hb_screen_caps_build(")
    detail_at = src.find("void hb_screen_caps_detail_build(", build_at + 1)
    body = src[build_at:detail_at] if build_at >= 0 and detail_at > build_at else ""
    for m in re.finditer(r'section\(parent, (SEC_\w+|"[^"]+")\)', body):
        tok = m.group(1)
        drawn.append(sec_names.get(tok, tok.strip('"')))
    doc = re.sub(r"\s+", " ", open(LAYOUT, encoding="utf-8", errors="replace").read())
    sec = doc[doc.find("## 7."):] if doc.find("## 7.") >= 0 else ""
    if "## 8." in sec:
        sec = sec[:sec.index("## 8.")]
    if not sec:
        layout_bad.append("%s has no section 7, so the capability page's document was not read" % LAYOUT)
    elif fmt_m is None:
        layout_bad.append("%s has no snprintf format in hb_caps_counts_line, so there is no count line to compare "
                          "the document with" % CAPS_SRC)
    elif not drawn:
        layout_bad.append("%s draws no section() heading in hb_screen_caps_build, so there is no order to compare "
                          "the document with" % CAPS_SRC)
    else:
        fmt = fmt_m.group(1)
        if ("`%s`" % fmt) not in sec:
            layout_bad.append("%s section 7 does not quote the count line the page draws (`%s`) - the page reads it "
                              "from hb_caps_counts_line(), so the document is the only copy that can drift"
                              % (LAYOUT, fmt))
        at = sec.find("in this order:")
        order_txt = sec[at:at + 200] if at >= 0 else ""
        listed = sorted([s for s in drawn if s in order_txt], key=order_txt.index)
        if listed != drawn:
            layout_bad.append("%s section 7's section order is %s and %s draws %s"
                              % (LAYOUT, ", ".join(listed) if listed else "not stated", CAPS_SRC, ", ".join(drawn)))
        stated = re.search(r"then (\w+) sections", sec)
        if stated and stated.group(1) in WORD_NUM and WORD_NUM[stated.group(1)] != len(drawn):
            layout_bad.append("%s section 7 says %s sections and %s draws %d"
                              % (LAYOUT, stated.group(1), CAPS_SRC, len(drawn)))

if site_bad or layout_bad:
    for b in site_bad + layout_bad:
        print("check_doc_counts: " + b)
    sys.exit(1)

for b in bad:
    print("check_doc_counts: a document quotes a suite's count: " + b)
if bad:
    print("check_doc_counts: %d quoted count(s) in %d document(s) - the runner prints the number, and a page that "
          "copies it rots (Q312 closed)" % (len(bad), scanned))
    sys.exit(1)
print("check_doc_counts: %d document(s) and %d site page(s), none quotes a suite's count; the README's and the "
      "install page's register counts equal the generated table's (%d rows, parts adding to the total); LAYOUT "
      "section 7 quotes the page's own count line and its %d sections in the order the builder draws them"
      % (scanned, site_pages, readme_nums[0], len(drawn)))
