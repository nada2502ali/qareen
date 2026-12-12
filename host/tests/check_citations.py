#!/usr/bin/env python3
"""Every Q-number the tree cites has to resolve to a row.

A comment that cites a row is a promise: it says a defect was registered and is being held
somewhere. Q434 closed and Q435 closed were cited in hb_trust.c while neither existed in the register, so
both were lost and found again. This is the same shape as a header that stamps a tree it was
not measured at: a claim about the ledger that nothing checks.

Usage: check_citations.py [root]        root defaults to two directories above this file.
Exit 0 when every cited number resolves, 1 otherwise, with the offending sites named.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.dirname(HERE))
AUDIT = os.path.join(ROOT, "docs", "AUDIT")
# graphify-out is a generated view of the tree, refreshed on request by the code-graph workflow, and it quotes
# whatever the docs and comments said when it was built. It is not a citation site: nobody edits it, and requiring it
# to carry no stale number would mean every closed row has to be scrubbed out of a 27 MB JSON, which is why the
# first attempt to refresh it here made this checker report 105 unresolved numbers instead of one.
# lvgl is vendored code, and its own comments write "Q1 closed / Q2 closed / Q3 closed" for the quarters of an arc: read as ledger
# citations they are row numbers nobody wrote, and the sweep of closed citations marked two of them. Vendored
# code is not a place this tree makes promises about its own rows.
SKIP_DIRS = {".git", "vendor", "build", "node_modules", "__pycache__", "managed_components", "graphify-out",
             "lvgl"}
EXTS = (".c", ".h", ".py", ".sh", ".md", ".txt", ".json", ".cmake", ".yml")
# A citation may say the row is closed - "Q552 closed", "Q552 (closed)", "Q552, closed" - and that is the form
# the ruling accepts: the code still names the row it exists for, and the reader is not sent to an open row that
# is not there. The word is a claim about closes.tsv, so it is checked against it in both directions: a closed row
# cited plainly is a hazard, and a row that is not closed cited as closed is a false claim about the ledger.
# The three accepted forms are "Q552 closed", "Q552 (closed)" and "Q552, closed". A hyphen is not one of them:
# "Q742 - closed rows cited as live" is a description of a gate, not a claim that Q742 is closed, and reading
# the dash as a separator made the checker accuse the tree of a false statement about the ledger.
CITE = re.compile(r"\bQ(\d+)\b(\s*[\(\[\]):,;.]*\s*(?i:closed)\b)?")


def numbers(path, column=0):
    out = set()
    try:
        lines = open(path, encoding="utf-8", errors="replace").read().splitlines()
    except OSError:
        return out
    for line in lines:
        if line.startswith("#"):
            continue
        fields = line.split("|") if path.endswith(".txt") else line.split("\t")
        if len(fields) <= column:
            continue
        m = re.match(r"\s*Q?(\d+)\s*$", fields[column])
        if m:
            out.add(int(m.group(1)))
    return out


# Q541 closed: a page may cite a row, but it may not state the row's state - the ledger is the one owner of that
# fact, and a page that copies it states a second, older answer. The shape this reads is a Markdown table row whose
# first cell names a Q number, and the word "closed" (or its absence) in the first two cells. It is a text matcher:
# it would be fooled by a state written in prose ("Q271 closed is done") or in a third column, and by a row named inside a
# sentence rather than a table - the rule covers the table form, which is the form the pages use. An empty scan is a
# failure, because a checker that reads no page has measured nothing.
TABLE_ROW = re.compile(r"^\|\s*([^|]*Q\d+[^|]*)\|\s*([^|]*)\|")


def state_claims():
    docs = os.path.join(ROOT, "docs")
    out = []
    for dirpath, dirnames, filenames in os.walk(docs):
        dirnames[:] = [d for d in dirnames if d != "AUDIT"]
        for fn in sorted(filenames):
            if not fn.endswith(".md") or fn == "REGISTER.md":
                continue
            p = os.path.join(dirpath, fn)
            for i, ln in enumerate(open(p, encoding="utf-8", errors="replace").read().splitlines(), 1):
                m = TABLE_ROW.match(ln)
                if not m:
                    continue
                head = (m.group(1) + " | " + m.group(2)).lower()
                for n in re.findall(r"Q(\d+)", m.group(1)):
                    out.append((int(n), "closed" in head, "%s:%d" % (os.path.relpath(p, ROOT), i)))
    return out


def main():
    open_rows = numbers(os.path.join(AUDIT, "register-open.txt"))
    closed = numbers(os.path.join(AUDIT, "closes.tsv"))
    folded = numbers(os.path.join(AUDIT, "folds.tsv"))
    # A number the register once carried and has since closed is still a resolved citation.
    # The register file holds only the open rows and closes.tsv only the closes this ledger
    # measured, so without this index a citation of an old row reads as a promise into empty
    # space. The index is one number per line; a tree that has none gets the narrow check.
    index = set()
    try:
        for line in open(os.path.join(AUDIT, "cited-index.txt"), encoding="utf-8"):
            m = re.match(r"\s*Q?(\d+)\s*$", line)
            if m:
                index.add(int(m.group(1)))
    except OSError:
        pass
    # The untracked baseline holds numbers that were cited before the ledger covered them. They are grandfathered,
    # not resolved, and the tree's own gate requires the baseline to only shrink - so they are counted and named
    # separately instead of being reported as unresolved citations, which would make this checker disagree with the
    # gate about the same fact and quote a number that is really the baseline's size.
    baselined = set()
    bp = os.path.join(AUDIT, "untracked-baseline.txt")
    if os.path.exists(bp):
        baselined = {int(x) for x in open(bp, encoding="utf-8").read().split() if x.isdigit()}
    known = open_rows | closed | folded | index | baselined
    if not known:
        print("check_citations: no rows read from %s - 0 of 0 is not a pass" % AUDIT)
        return 1
    cited = {}
    for base, dirs, files in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for f in files:
            if not f.endswith(EXTS):
                continue
            p = os.path.join(base, f)
            rel = os.path.relpath(p, ROOT)
            if rel.startswith("docs/AUDIT/"):
                continue
            # The register pages are generated from the ledger the scan already reads at its source: every citation
            # in them is a row's own text, so reading them here would judge the ledger by quoting itself, and a row
            # that describes an older row would make the checker red for writing the truth.
            if rel in ("docs/REGISTER.md", "docs/CLAIMS.md", "docs/VERDICTS.md"):
                continue
            try:
                text = open(p, encoding="utf-8", errors="replace").read()
            except OSError:
                continue
            for i, line in enumerate(text.splitlines(), 1):
                for m in CITE.finditer(line):
                    cited.setdefault(int(m.group(1)), []).append(("%s:%d" % (rel, i), bool(m.group(2))))
    unresolved = sorted(n for n in cited if n not in known)
    # A number is a hazard only where it is written plainly: a site that says the row is closed is the form the
    # ruling accepts, and it is checked below instead.
    closed_but_cited = sorted(n for n in cited if n in closed and any(not mk for _, mk in cited[n]))
    # False only where the ledger carries the row and does not close it. A number on the untracked baseline is one
    # the ledger says nothing about, so "closed" beside it cannot be checked against anything and is not a lie the
    # checker can name; those stay counted with the rest of the baseline.
    marked_not_closed = sorted(n for n in cited
                               if any(mk for _, mk in cited[n]) and n in known and n not in closed)
    # The closed-row baseline: a comment that cites a closed row as if it were live is a reading hazard, not a
    # defect, so the 55 that were already there when the ruling was made are grandfathered and the list may not
    # grow. A new one is a finding. An entry whose citation is gone must be deleted, or the list becomes a place
    # the hazard retires into. The file is looked for in the tree's docs/AUDIT first and beside this checker
    # second, so the drop directory works before the builder has wired the file in.
    for cand in (os.path.join(AUDIT, "closed-cited-baseline.txt"),
                 os.path.join(HERE, "qareen-closed-cited-baseline.txt")):
        if os.path.exists(cand):
            closed_base = {int(x) for x in open(cand, encoding="utf-8").read().split() if x.isdigit()}
            closed_base_path = cand
            break
    else:
        closed_base, closed_base_path = set(), ""
    # The debt is 71 rows, recorded in docs/AUDIT/closed-cited-baseline.txt on the owner's ruling: those citations
    # predate the convention and are left unmarked on purpose, because a script rewriting 165 lines across 61 files
    # would destroy the blame on every one of them, and this repository's audit trail is the product. The cap is a
    # ratchet: it may go down, and a change that needs it to go up is a decision recorded in DECISIONS with its
    # reason, not a number edited here. A citation of a closed row that is NOT in the baseline fails immediately, so
    # the debt cannot grow while the past is left alone.
    #
    # The hole, named rather than papered over: the baseline is per NUMBER, so a new site that cites a number already
    # on the list is not a finding. It is the price of not keying the debt to file:line, which any edit above a line
    # would break. What it means in practice is that the ratchet stops the debt spreading to new rows, not that every
    # new citation of an old row is caught.
    CLOSED_BASE_CAP = 71
    if not closed_base_path:
        print("check_citations: FAIL no closed-cited baseline - every closed row cited as live is a finding "
              "and nothing grandfathers the existing ones")
        closed_new, closed_stale = closed_but_cited, []
    else:
        closed_new = [n for n in closed_but_cited if n not in closed_base]
        closed_stale = sorted(n for n in closed_base if n not in closed_but_cited)
        for n in closed_new:
            # Every site, one per line. The list used to be cut at 200 characters, so the line a reader was told to
            # fix was sometimes not the line that made the number a finding: a pass that patched exactly the locations
            # printed here changed the count by one out of seventy-one. A finding names all of its sites or it does not
            # name them.
            sites = [where for where, mk in cited[n] if not mk]
            print("check_citations: FAIL Q%d is closed and cited as live at %s - a closed row is written as "
                  "closed, so the reader does not have to go and look" % (n, sites[0]))
            for extra in sites[1:]:
                print("check_citations:      also at %s" % extra)
        for n in closed_stale:
            print("check_citations: FAIL baseline entry Q%d no longer cites a closed row - delete the entry, "
                  "or the baseline becomes a place the hazard retires into" % n)
        # Printed on every run, whether or not there is a finding: "no findings" and "the debt is parked here" must
        # not look the same to a reader.
        print("check_citations: closed-cited debt %d of %d - ratchet down only; a citation of a closed row that is "
              "not on this list fails" % (len(closed_base), CLOSED_BASE_CAP))
        if len(closed_base) > CLOSED_BASE_CAP:
            print("check_citations: FAIL the closed-cited baseline holds %d entries, over its %d - it may "
                  "not grow" % (len(closed_base), CLOSED_BASE_CAP))
            closed_new = closed_new or [0]
    for n in marked_not_closed:
        print("check_citations: Q%d is cited as closed and is not in closes.tsv at %s - the word is a claim about "
              "the ledger, and this one is false"
              % (n, ", ".join(where for where, mk in cited[n] if mk)[:200]))
    for n in unresolved:
        print("check_citations: Q%d is cited and resolves to no row: %s"
              % (n, ", ".join(where for where, _ in cited[n][:4])))
    # Q541 closed: no page states a row's state in a table row of its own.
    claims = state_claims()
    if not claims:
        print("check_citations: FAIL no table row in docs/ names a row - this rule read no page, which is not a pass")
        state_bad = [0]
    else:
        state_bad = []
        for n, says_closed, where in claims:
            if n in closed and not says_closed:
                state_bad.append("Q%d is closed in closes.tsv and %s does not say closed - a page that states a "
                                 "row's state is a second owner of the ledger (Q541 closed)" % (n, where))
            elif n in open_rows and says_closed:
                state_bad.append("Q%d is an open row and %s says closed (Q541 closed)" % (n, where))
            elif n not in known:
                state_bad.append("Q%d is named by %s and resolves to no row (Q541 closed)" % (n, where))
    for b in state_bad[:10]:
        print("check_citations: FAIL " + b)

    print("check_citations: %d distinct numbers cited, %d unresolved, %d on the untracked baseline, "
          "%d closed and cited as live, %d cited as closed that are not, %d in the cited index"
          % (len(cited), len(unresolved), len(baselined & set(cited)), len(closed_but_cited),
             len(marked_not_closed), len(index)))
    print("check_citations: closed-cited baseline: %d entries, %d new, %d stale (%s)"
          % (len(closed_base), len(closed_new), len(closed_stale), closed_base_path or "none"))
    print("check_citations: %d table row(s) in docs/ name a row, and each agrees with the ledger" % len(claims))
    # Rule 16: a gate's last line is its verdict. This one printed its FAIL lines first and its ok line last, so a
    # reader of the tail - and the gate runner, which reports the tail - could not tell a pass from a failure.
    if unresolved or closed_new or closed_stale or marked_not_closed or state_bad:
        print("check_citations: FAILED - %d unresolved, %d closed cited as live, %d cited as closed that are not, "
              "%d state problems" % (len(unresolved), len(closed_new), len(marked_not_closed), len(state_bad)))
        return 1
    print("check_citations: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
