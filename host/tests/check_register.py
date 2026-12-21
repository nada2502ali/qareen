#!/usr/bin/env python3
"""Every Q-number cited in this tree has a ledger row, and the register page is generated.

The question this answers is the one that found the two ledgers: a number can be cited in a
source comment or a docs line and have no row anywhere, so a reader who looks it up finds
nothing while the code says the finding is tracked. That is worse than no citation, because
it reads as tracking.

Five things are checked, and each one has a failing direction:

1. A Q-number cited anywhere in the tree that has no row in the ledger and is not in
   docs/AUDIT/untracked-baseline.txt fails, naming the file and line. The baseline holds the
   numbers cited before the ledger covered them; they are not backfilled, and every new
   citation needs a row in the same commit that adds it.
2. A baseline number that now HAS a row fails, so the baseline only shrinks. A grandfather
   list that nobody prunes becomes the new place where numbers go to be forgotten.
3. docs/REGISTER.md must equal what docs/AUDIT/gen_register.py produces, so a hand edit is a
   defect rather than a second source of truth.
4. The last commit's message may not claim a state the tree does not have: a number it says is
   closed needs a row in closes.tsv, and a number it says was filed needs a row anywhere in the
   ledger. A message is the one artefact of a commit nothing else reads, and on 2026-12-11 one
   said a row was filed that had no row and another was closed while its close still carried a
   draft's words (Q798). With no git this rule says so and checks nothing; the other four still
   hold.
5. The close path is all-or-nothing (docs/AUDIT/close_row.py --selftest): a refused close and a
   write that fails partway must leave all three files byte-identical, and the same session that
   produced Q798 is why. A close touches closes.tsv, register-open.txt and verdicts.txt, and two
   of the three is a tree that says two things at once.

A tree with no citations at all fails too: 0 of 0 is not a pass.
"""
import os
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
AUDIT = ROOT / "docs/AUDIT"
PAGE = ROOT / "docs/REGISTER.md"
SKIP_DIRS = {".git", "build", "obj", "node_modules", "vendor", "AUDIT"}
SKIP_FILES = {PAGE}
Q = re.compile(r"\bQ(\d{1,3})\b")


def last_commit_claims(root):
    """(number, kind) for each claim the last commit's message makes about a ledger row.

    kind is "closed" or "filed". The message is read, then the claim is checked against the files:
    a message is the one artefact of a commit that nothing else verifies, and on 2026-12-11 one
    claimed a row was filed that had no row anywhere while another was called closed with its close
    still carrying a draft's words (Q798). Returns (None, reason) when git cannot name the commit.
    """
    try:
        r = subprocess.run(["git", "log", "-1", "--format=%B"], cwd=str(root),
                           capture_output=True, text=True, timeout=20)
    except (OSError, subprocess.SubprocessError):
        return None, "no git here, so the last commit's claims were not checked"
    if r.returncode != 0:
        return None, ("git could not name the last commit (%s), so its claims were not checked"
                      % r.stderr.strip()[:60])
    out = []
    for m in re.finditer(r"\bQ(\d{1,3})\b", r.stdout):
        tail = r.stdout[m.end():m.end() + 60].lower()
        if re.match(r"[\s,;:.\-]*(is |was )?(closed|closes|closing)\b", tail):
            out.append((int(m.group(1)), "closed"))
        elif re.match(r"[\s,;:.\-]*(is |was )?(filed|opened|added)\b", tail):
            out.append((int(m.group(1)), "filed"))
    return out, None


def ledger():
    open_ids, closed_ids = set(), set()
    for l in (AUDIT / "register-open.txt").read_text(encoding="utf-8").splitlines():
        m = re.match(r"^Q(\d+) \|", l)
        if m:
            open_ids.add(int(m.group(1)))
    for l in (AUDIT / "closes.tsv").read_text(encoding="utf-8").splitlines():
        if l and not l.startswith("#") and l.split("\t")[0].isdigit():
            closed_ids.add(int(l.split("\t")[0]))
    base = {int(x) for x in (AUDIT / "untracked-baseline.txt").read_text(encoding="utf-8").split()
            if x.isdigit()}
    folded = set()
    fp = AUDIT / "folds.tsv"
    if fp.exists():
        for l in fp.read_text(encoding="utf-8").splitlines():
            if l and not l.startswith("#") and l.split("\t")[0].isdigit():
                folded.add(int(l.split("\t")[0]))
    return open_ids, closed_ids, base, folded


def citations():
    out = []
    for p in ROOT.rglob("*"):
        if not p.is_file() or p.suffix not in {".c", ".h", ".py", ".md", ".json", ".txt", ".sh"}:
            continue
        if p in SKIP_FILES or SKIP_DIRS & set(p.relative_to(ROOT).parts):
            continue
        try:
            text = p.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        for i, line in enumerate(text.splitlines(), 1):
            for m in Q.finditer(line):
                out.append((int(m.group(1)), p.relative_to(ROOT), i))
    return out


def main():
    open_ids, closed_ids, base, folded = ledger()
    cites = citations()
    if not cites:
        sys.exit("check_register: no Q-number is cited anywhere in the tree - the scan or the "
                 "tree changed, and 0 of 0 is not a pass")
    known = open_ids | closed_ids | folded | base
    new = sorted({(n, f, l) for n, f, l in cites if n not in known})
    stale = sorted(base & (open_ids | closed_ids | folded))
    bad = 0
    for n, f, l in new[:10]:
        print("check_register: Q%d is cited at %s:%d and has no ledger row" % (n, f, l))
    if new:
        bad = 1
        print("check_register: %d citation(s) of numbers with no row; add a row in the same commit "
              "that adds the citation" % len(new))
    verdict_ids = set()
    for l in (AUDIT / "verdicts.txt").read_text(encoding="utf-8").splitlines():
        m = re.match(r"^Q(\d+) \|", l)
        if m:
            verdict_ids.add(int(m.group(1)))
    if verdict_ids != open_ids:
        bad = 1
        print("check_register: the verdict file and the open register do not cover the same rows - "
              "verdict only: %s; open only: %s"
              % (", ".join("Q%d" % n for n in sorted(verdict_ids - open_ids)[:8]) or "none",
                 ", ".join("Q%d" % n for n in sorted(open_ids - verdict_ids)[:8]) or "none"))
    contradictory = sorted(folded & (open_ids | closed_ids))
    if contradictory:
        bad = 1
        print("check_register: %s are folded into another row and also carry a row of their own; "
              "a fold and a row are two answers to one question"
              % ", ".join("Q%d" % n for n in contradictory))
    if stale:
        bad = 1
        print("check_register: %s now have ledger rows and must leave untracked-baseline.txt"
              % ", ".join("Q%d" % n for n in stale))
    # Every generator below is asked for its output in a temporary directory (QAREEN_AUDIT_OUT), and the comparison is
    # between what it produced and what is on disk. The generators used to be run against the tree, so the check that
    # exists to report a stale count repaired it first and then reported a file that already agreed with its rows: the
    # instrument answered its own question, and the drift it was written for was invisible. Nothing here writes to a
    # register file, ever - a check that repairs what it measures cannot fail on it.
    outdir = tempfile.mkdtemp(prefix="qareen-audit-")
    gen_env = dict(os.environ, QAREEN_AUDIT_OUT=outdir)
    before = (AUDIT / "verdicts.txt").read_text(encoding="utf-8")
    gv = subprocess.run([sys.executable, str(AUDIT / "gen_verdicts.py")], capture_output=True, text=True,
                        env=gen_env)
    if gv.returncode != 0:
        print("check_register: gen_verdicts.py failed: %s" % (gv.stderr or gv.stdout).strip())
        return 1
    after = (pathlib.Path(outdir) / "verdicts.txt").read_text(encoding="utf-8")
    # The verdicts header carries counts, not a commit stamp: the stamp moved to MANIFEST.txt with the hashes,
    # because a stamp inside a sealed file changes with every commit and the seal then only verifies on the
    # commit it was sealed on. So the compare is exact - a count that disagrees fails, and nothing is normalised.
    if before != after:
        bad = 1
        was = before.splitlines()[1] if len(before.splitlines()) > 1 else ""
        now = after.splitlines()[1] if len(after.splitlines()) > 1 else ""
        print("check_register: verdicts.txt says %r and its rows say %r; the header is written from the rows, so a "
              "hand-typed one is a count nothing can fail on. Nothing was rewritten - run "
              "docs/AUDIT/gen_verdicts.py and commit the result" % (was, now))
    # The open register's second line is a count about the rows below it, so gen_register writes it. If the file on
    # disk carried a different number, someone typed it, and the page and the ledger were then two counts of one thing
    # taken at different moments - the exact state that read 225, 224 and 233 on 2026-12-10.
    header_before = (AUDIT / "register-open.txt").read_text(encoding="utf-8").splitlines()
    header_before = header_before[1] if len(header_before) > 1 else ""
    gen = subprocess.run([sys.executable, str(AUDIT / "gen_register.py")], capture_output=True, text=True,
                         env=gen_env)
    if gen.returncode != 0:
        print("check_register: gen_register.py failed: %s" % (gen.stderr or gen.stdout).strip())
        return 1
    # The CLAIMS summary line is the same defect one document over: a tally typed beside the rows it counts. It is
    # written by gen_claims.py, and a file whose line the generator had to correct was typed.
    claims_before = (AUDIT.parent / "CLAIMS.md").read_text(encoding="utf-8")
    gc = subprocess.run([sys.executable, str(AUDIT / "gen_claims.py")], capture_output=True, text=True, env=gen_env)
    if gc.returncode != 0:
        print("check_register: gen_claims.py failed: %s" % (gc.stderr or gc.stdout).strip())
        return 1
    claims_after = (pathlib.Path(outdir) / "CLAIMS.md").read_text(encoding="utf-8")
    if claims_before != claims_after:
        bad = 1
        was = [l for l in claims_before.splitlines() if l[:1].isdigit() and " claims: " in l]
        now = [l for l in claims_after.splitlines() if l[:1].isdigit() and " claims: " in l]
        print("check_register: the CLAIMS summary line said %r and its rows say %r; it is written from the rows, so a "
              "hand-typed one is a count nothing can fail on"
              % (was[0] if was else "", now[0] if now else ""))
    generated = pathlib.Path(outdir) / "register-open.txt"
    # A comparison against a file the generator did not write is not a comparison: this fell back to the tree's own
    # line when the output was missing, so a header the generator had skipped compared equal to itself. On 2026-12-20 a
    # hand-written header and a generator that silently skipped it were both green together because of that fallback.
    if not generated.exists():
        bad = 1
        print("check_register: gen_register.py produced no register-open.txt to compare against, so the header was "
              "never checked - a comparison against nothing agrees with everything")
        header_after = header_before
    else:
        header_after = generated.read_text(encoding="utf-8").splitlines()
        header_after = header_after[1] if len(header_after) > 1 else ""
    if header_before != header_after:
        bad = 1
        # Both lines in full: the difference is usually the count, but on 2026-12-20 it was the wording, and a message
        # that prints only the count read "says ' 332 open' and its rows number ' 332 open'" for two different lines.
        print("check_register: register-open.txt's header is %r and the generator writes %r; the header is written "
              "from the rows, so a hand-typed one is a line nothing can fail on. Nothing was rewritten - run "
              "docs/AUDIT/gen_register.py and commit the result" % (header_before, header_after))
    page_now = (pathlib.Path(outdir) / "REGISTER.md")
    if page_now.exists() and page_now.read_text(encoding="utf-8") != PAGE.read_text(encoding="utf-8"):
        bad = 1
        print("check_register: docs/REGISTER.md does not match the ledger; a hand edit to a generated page is a "
              "defect, and nothing was regenerated - run docs/AUDIT/gen_register.py and commit the result")
    elif "is current" not in gen.stdout:
        bad = 1
        print("check_register: gen_register.py did not report the page as current: %s"
              % (gen.stderr or gen.stdout).strip()[:200])
    # The proof column: every row says how its claim is held, one word, and a row that says "read" is a
    # claim only the source supports. That count is the size of the hole, so it is printed every run.
    WORDS = ("rule", "frame", "read", "none", "folded", "dropped")
    tally = {w: 0 for w in WORDS}
    # Rule 34: an open row and a close mean opposite things. An open row says how its claim was entered, a close says
    # how it was held. Summed, the two produce a number that reads as whichever half the reader is thinking about: on
    # 2026-12-10 "204 read of 367" was read as 204 closes resting on a reading, when 190 of the 204 were open rows and
    # the closed set was 112 rule and 31 frame. The total stays for the historical line, and the split is printed with it.
    by_status = {"open": {w: 0 for w in WORDS}, "closed": {w: 0 for w in WORDS}}
    for l in (AUDIT / "register-open.txt").read_text(encoding="utf-8").splitlines():
        if not re.match(r"^Q\d+ \|", l):
            continue
        f = [x.strip() for x in l.split("|")]
        p = f[3] if len(f) > 3 else ""
        if p not in WORDS:
            bad = 1
            print("check_register: %s carries no proof word (%r) - one of rule, frame, read, none" % (f[0], p))
        else:
            tally[p] += 1
            by_status["open"][p] += 1
    for l in (AUDIT / "closes.tsv").read_text(encoding="utf-8").splitlines():
        if not l or l.startswith("#"):
            continue
        f = l.split("\t")
        if not f[0].isdigit():
            continue
        p = f[-1].strip()
        if p not in WORDS:
            bad = 1
            print("check_register: the close of Q%s carries no proof word (%r) as its last column" % (f[0], p))
        else:
            tally[p] += 1
            by_status["closed"][p] += 1
    # Rule 36: a closed row carries a proof word, or it says it was dropped and why. "none" is not a proof: a closed row
    # that names no proof is a green gate with debt behind it, one layer down. Three rows (Q1 closed, Q4 closed, Q5 closed) are the legitimate
    # case - numbers that never held a claim of the builder's, dropped by the owner's decision of 2026-12-08 - and they say
    # so in the row rather than leaving a blank where a proof would be.
    for l in (AUDIT / "closes.tsv").read_text(encoding="utf-8").splitlines():
        f = l.split("\t")
        if len(f) != 8 or not f[0].isdigit():
            continue
        w = f[7].strip()
        if w == "none":
            bad = 1
            print("check_register: the close of Q%s carries no proof word at all - name the proof, or say the row was "
                  "dropped and why" % f[0])
        if w == "dropped":
            if not f[2].strip().lower().startswith("dropped with reason"):
                bad = 1
                print("check_register: Q%s says it was dropped and does not say why it had no claim" % f[0])
            if "decision" not in f[4]:
                bad = 1
                print("check_register: Q%s says it was dropped and its proof column does not name the decision behind it" % f[0])
    # Rule 35: a folded row is held by the row it folded into, not by a proof of its own. A row that keeps its own proof
    # word after being folded is claiming a proof it no longer carries - the same defect as a ceiling measured against a
    # height the body did not keep - and it is invisible, because the row looks complete.
    for l in (AUDIT / "closes.tsv").read_text(encoding="utf-8").splitlines():
        f = l.split("\t")
        if len(f) != 8 or not f[0].isdigit():
            continue
        m = re.search(r"FOLDED into (Q\d+)", f[2], re.I)
        if not m:
            if f[7].strip() == "folded":
                bad = 1
                print("check_register: Q%s says its proof is 'folded' and names no row it folded into" % f[0])
            continue
        if f[7].strip() != "folded":
            bad = 1
            print("check_register: Q%s was folded into %s and still claims a proof of its own (%r)"
                  % (f[0], m.group(1), f[7].strip()))
        if ("proof is %s" % m.group(1)) not in f[4]:
            bad = 1
            print("check_register: Q%s was folded into %s and its proof column does not name that row" % (f[0], m.group(1)))
    # Closed is two facts: the defect was fixed, or it was already gone and the work was the guard that keeps it
    # gone. A closed count that mixes them overstates the first, so every close from the marker's row on says which
    # one it is, and the page can be read without opening commits.
    marker = 396
    mf = AUDIT / "close-marker-from.txt"
    if mf.exists():
        for l in mf.read_text(encoding="utf-8").splitlines():
            if l.strip().isdigit():
                marker = int(l.strip())
    bf = AUDIT / "close-marker-baseline.txt"
    before = set()
    if bf.exists():
        before = {l.strip() for l in bf.read_text(encoding="utf-8").splitlines()
                  if l.strip() and not l.startswith("#")}
    kinds = {"fixed": 0, "already-gone + guard": 0, "unmarked": 0}
    for l in (AUDIT / "closes.tsv").read_text(encoding="utf-8").splitlines():
        if not l or l.startswith("#"):
            continue
        f = l.split("\t")
        if not f[0].isdigit() or len(f) < 4:
            continue
        why = f[3].strip()
        if why.startswith("fixed:"):
            kinds["fixed"] += 1
        elif why.startswith("already-gone + guard:"):
            kinds["already-gone + guard"] += 1
        else:
            kinds["unmarked"] += 1
            if f[0] not in before:
                bad = 1
                print("check_register: the close of Q%s does not say whether the defect was fixed or already gone - "
                      "every close not listed in close-marker-baseline.txt begins with 'fixed:' or "
                      "'already-gone + guard:' (the marker starts at Q%d)" % (f[0], marker))
    # One claim, one record: a number cannot be open and closed at once, and the page's line count must equal
    # the number of distinct ids, or two records of one row are hiding behind a count that looks right.
    both = sorted(open_ids & closed_ids)
    if both:
        bad = 1
        print("check_register: %s are open and closed at the same time - one claim, one record"
              % ", ".join("Q%d" % n for n in both[:10]))
    for name, ids in (("register-open.txt", open_ids), ("closes.tsv", closed_ids)):
        lines_n = 0
        for l in (AUDIT / name).read_text(encoding="utf-8").splitlines():
            if (re.match(r"^Q\d+ \|", l) if name.endswith(".txt") else re.match(r"^\d+\t", l)):
                lines_n += 1
        if lines_n != len(ids):
            bad = 1
            print("check_register: %s holds %d row line(s) for %d distinct id(s) - a count and a set that "
                  "disagree mean a duplicate" % (name, lines_n, len(ids)))
    # One row per number: two rows for one id are two records of one claim, and the counts then disagree -
    # the page counts lines and this checker counts ids, which is how a duplicate survived a night of drops.
    for name in ("register-open.txt", "closes.tsv"):
        seen, dup = set(), []
        for l in (AUDIT / name).read_text(encoding="utf-8").splitlines():
            m = re.match(r"^Q(\d+) \|", l) if name.endswith(".txt") else re.match(r"^(\d+)\t", l)
            if not m:
                continue
            n = int(m.group(1))
            if n in seen:
                dup.append(n)
            seen.add(n)
        if dup:
            bad = 1
            print("check_register: %s carries %s twice - two rows for one number are two records of one claim"
                  % (name, ", ".join("Q%d" % n for n in sorted(set(dup)))))
    ids_path = AUDIT / "ids-all.txt"
    if ids_path.exists():
        ever = {int(x) for x in ids_path.read_text(encoding="utf-8").split() if x.isdigit()}
        gone = sorted(ever - (open_ids | closed_ids | folded))
        if gone:
            bad = 1
            print("check_register: %s were in this ledger before and are in none of the open rows, the closes or "
                  "the folds now - a row that can vanish between drops fails the citation that names it"
                  % ", ".join("Q%d" % n for n in gone[:12]))
    # The drop is one artefact: six files that only make sense together. The manifest carries their hashes,
    # so a partial copy or a copy from two regenerations fails here rather than as a contradiction in the
    # tree. It is checked, never written, by this script - writing it here would make the check vacuous.
    import hashlib
    man = AUDIT / "MANIFEST.txt"
    if not man.exists():
        bad = 1
        print("check_register: docs/AUDIT/MANIFEST.txt is missing - the six files of a drop cannot be shown to "
              "belong together without it")
    else:
        # A seal that names a commit is the one claim in it a reader cannot check. The hashes are checkable by anyone
        # with the clone and sha256sum; a sha names the tree the writer had, not the tree the reader holds, so a stamp
        # carried through a rebase or a patch names a commit that is in no clone - MANIFEST.txt said
        # "measured at 6fa93fa1" on 2026-12-20 and no repository held that commit. Refused here, before the hashes,
        # so the seal cannot come back to naming a tree it cannot show.
        man_lines = man.read_text(encoding="utf-8").splitlines()
        stamps = [l for l in man_lines if l.startswith("#") and re.search(r"\bmeasured at\b", l)]
        if stamps:
            bad = 1
            print("check_register: MANIFEST.txt names a commit (%s) - a reader cannot check that: the six hashes "
                  "describe the tree this file is committed in, and a stamp names the tree the writer had, so a "
                  "rebase or a patch leaves it naming a commit in no clone" % stamps[0].lstrip("# "))
        for line in man_lines:
            if not line.strip() or line.startswith("#"):
                continue
            h, name = line.split("  ", 1)
            p = (AUDIT / name).resolve()  # names are paths from docs/AUDIT, so ../REGISTER.md resolves
            if not p.exists():
                bad = 1
                print("check_register: %s is in the manifest and not in the tree" % name)
                continue
            if hashlib.sha256(p.read_bytes()).hexdigest() != h:
                bad = 1
                print("check_register: %s does not match the manifest - it has changed since the drop was "
                      "sealed, so this tree holds files from two different regenerations" % name)
    # Rule 4: what the last commit said, against what the files hold. The claim is read from the
    # message and checked against the ledger, never the other way round: the message is a claim, the
    # files are the state, and the commit that follows this check is the one a reader will quote.
    claims, why = last_commit_claims(ROOT)
    if why:
        print("check_register: %s" % why)
    elif claims:
        agree = 0
        for n, kind in claims:
            if kind == "closed" and n in closed_ids:
                agree += 1
            elif kind == "filed" and n in (closed_ids | open_ids | folded):
                agree += 1
            elif kind == "closed":
                bad = 1
                print("check_register: the last commit says Q%d is closed and closes.tsv has no row for it - a "
                      "message may not claim a state the tree does not have" % n)
            else:
                bad = 1
                print("check_register: the last commit says Q%d was filed and no ledger row holds it - a message "
                      "may not claim a state the tree does not have" % n)
        print("check_register: the last commit claims %s; %d of %d agree with the files"
              % (", ".join("Q%d %s" % (n, k) for n, k in claims), agree, len(claims)))
    # Rule 5: the close path itself. Its selftest is run here rather than as a gate of its own so the
    # register's rules stay one set with one command behind them.
    cp = subprocess.run([sys.executable, str(AUDIT / "close_row.py"), "--selftest"],
                        capture_output=True, text=True, timeout=120)
    line = [l for l in (cp.stdout or "").splitlines() if l.startswith("close_row selftest: ") and " of " in l]
    print("check_register: the close path - %s" % (line[0].split(": ", 1)[1] if line else "no summary line"))
    if cp.returncode != 0:
        bad = 1
        print("check_register: the close path does not land all-or-nothing: %s"
              % ((cp.stdout or cp.stderr or "no output").strip().splitlines()[-1]))
    print("check_register: closed by - %d fixed, %d already-gone + guard, %d unmarked (before Q%d)"
          % (kinds["fixed"], kinds["already-gone + guard"], kinds["unmarked"] - len(before), marker))
    print("check_register: proof - %d rule, %d frame, %d read, %d none, %d folded, %d dropped (%d rows)"
          % (tally["rule"], tally["frame"], tally["read"], tally["none"], tally["folded"], tally["dropped"], sum(tally.values())))
    # The split is a second count of the same rows, so it can drift from the total it explains. A split that no longer
    # adds up is not a presentation detail: it means one of the two loops stopped counting and the printed total is the
    # only number left, which is the reading rule 34 exists to stop.
    for w in WORDS:
        if by_status["open"][w] + by_status["closed"][w] != tally[w]:
            bad = 1
            print("check_register: the proof split does not add up for %r: open %d + closed %d != %d"
                  % (w, by_status["open"][w], by_status["closed"][w], tally[w]))
    for st in ("open", "closed"):
        t = by_status[st]
        print("check_register: proof by status - %s %d rows: %d rule, %d frame, %d read, %d none, %d folded, %d dropped"
              % (st, sum(t.values()), t["rule"], t["frame"], t["read"], t["none"], t["folded"], t["dropped"]))
    print("check_register: %d distinct numbers cited, %d open, %d closed, %d folded, %d untracked"
          % (len({n for n, _, _ in cites}), len(open_ids), len(closed_ids), len(folded), len(base)))
    return bad


if __name__ == "__main__":
    sys.exit(main())
