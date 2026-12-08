#!/usr/bin/env python3
"""Generate docs/REGISTER.md from the ledger under docs/AUDIT/.

The page is output, not writing. Every number on it is counted from a line in one of the
files below, and a number that cannot be counted reads "unknown" rather than a figure:

  docs/AUDIT/register-open.txt   a row is OPEN when it has a line here
  docs/AUDIT/closes.tsv          a row is CLOSED when it has a line here
  docs/AUDIT/folds.tsv           a number is FOLDED when its finding lives in another row
  docs/AUDIT/untracked-baseline.txt
                                 Q-numbers cited in the tree with no row anywhere

A close is a line in closes.tsv. The words used in any narrative - "closed",
"read-verified", "fixed as described" - have no effect on the count, which is why three
variants of that word produced three different wrong counts in one day.
"""
import pathlib
import re
import subprocess
import sys

AUDIT = pathlib.Path(__file__).resolve().parent
ROOT = AUDIT.parents[1]
OUT = ROOT / "docs/REGISTER.md"


def rows(path):
    try:
        text = path.read_text(encoding="utf-8")
    except OSError:
        sys.exit("gen_register: cannot read %s" % path)
    return [l for l in text.splitlines() if re.match(r"^Q\d+ \|", l)]


def tsv(name, comment="#"):
    p = AUDIT / name
    if not p.exists():
        return []
    out = []
    for l in p.read_text(encoding="utf-8").splitlines():
        if not l or l.startswith(comment):
            continue
        f = l.split("\t")
        if f[0].isdigit():
            out.append(f)
    return out


def baseline():
    p = AUDIT / "untracked-baseline.txt"
    if not p.exists():
        return []
    return [int(l) for l in p.read_text(encoding="utf-8").split() if l.isdigit()]


def tree():
    """The commit the generator is run in, or unknown.

    An archive carries no .git, so there is no commit to name and the honest stamp is
    "unknown" rather than the last hash somebody typed into the header by hand.
    """
    try:
        out = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT,
                             capture_output=True, text=True)
    except OSError:
        return "unknown"
    sha = out.stdout.strip()
    return sha if out.returncode == 0 and re.fullmatch(r"[0-9a-f]{7,40}", sha) else "unknown"


def stamp_header(path):
    """The register's own header is output, not writing.

    A header that says "measured at <hash>" over rows measured somewhere else is the same
    defect as a row that does not name its commit: the stamp has to come from the tree the
    generator runs in, and the count from the rows below it.
    """
    try:
        lines = path.read_text(encoding="utf-8").splitlines()
    except OSError:
        return
    if not lines or not lines[0].startswith("Qareen register - open rows"):
        return
    n = sum(1 for l in lines if re.match(r"^Q\d+ \|", l))
    tally = {"rule": 0, "frame": 0, "read": 0, "none": 0}
    for l in lines:
        if not re.match(r"^Q\d+ \|", l):
            continue
        f = [x.strip() for x in l.split("|")]
        p = f[3] if len(f) > 3 else "none"
        tally[p if p in tally else "none"] += 1
    legend = ("columns: id | status | measured at | proof | row text - proof is one word and says how the row's "
              "claim is held: rule (a named check goes red when the behaviour is broken, and it was watched going "
              "red), frame (a named frame shows it and the record carries the fact), read (only the source shows "
              "it), none (nothing has observed it). Now: %d rule, %d frame, %d read, %d none."
              % (tally["rule"], tally["frame"], tally["read"], tally["none"]))
    rule_line = ("a row is a claim in one sentence. A row that has decayed to a filename, a pass reference or a bare "
                 "number has lost its claim and cannot be closed honestly, because there is nothing to close: it goes "
                 "back to the pass that produced it and is restated from the check or the code that carries it, or it "
                 "is marked no recoverable claim with that pass and its date.")
    gone_line = ("a claim whose subject no longer exists closes on the check of what replaced it, not on the old "
                 "subject, or it will look verified forever against something that is gone.")
    proof2_line = ("a close that carries a rule records the rule's red run; the second proof - the gate running the "
                   "checker and going red - is recorded when the checker is wired, and until then the close says so.")
    noop_line = ("a green from a command that was overridden into doing nothing is not a green: a GATES= or TEST_SRC= "
                 "override has to be shown to have run the thing it names, and 'gates 0 of 0 ok' is a line about a loop "
                 "that ran nothing.")
    replay_line = ("a proof must be replayable by someone who has only the repository: a command that names a scratch "
                   "directory, a binary that is not in the tree or a copy that no longer exists is not evidence.")
    repro_line = ("the render binary embeds its build path, so its sha256 is comparable within one directory and not "
                  "across two; the restore check for a probe is the source diffed against a copy taken before it, plus "
                  "a clean tree.")
    sharp_line = ("a row must name a thing in the tree and what is wrong with it: \"the claim above\", \"see above\", "
                  "a bare filename and a pass reference all fail, whatever the row's length - length was never the test.")
    artifact_line = ("a gate is run on the artefact that ships, not on the tree it was built from: extract the drop "
                     "and run the checkers over what is in it, because a file laid down after the check is a file "
                     "nobody checked - and a checker that is itself a source file in the scanned tree has to be "
                     "clean of the thing it plants, so a plant that names a number names it by construction")
    excuse_line = ("every checker's excuse must name the exact thing it is excusing, at the line it is excusing it "
                   "on: an excuse a nearby line can satisfy is an excuse that will one night excuse the defect the "
                   "check was written for - check_scope_id excused any id write in a function that merely "
                   "contained the keep_id shape, and could not see Q218 come back")
    screen_line = ("a user-facing screen names nothing from the source: no .c or .h name, no hb_ symbol, no call "
                   "with parentheses, no Q number, no register id - the screen says what the person can do now.")
    keep = [l for l in lines[2:] if l.startswith("closed: derived")]
    want = ["Qareen register - open rows",
            "measured at the tree named in MANIFEST.txt: %d open, counted from the rows below, never carried "
            "forward" % n] + keep + [legend, rule_line, gone_line, proof2_line, noop_line, replay_line, repro_line, sharp_line, screen_line, excuse_line, artifact_line]
    at = next((i for i, l in enumerate(lines) if re.match(r"^Q\d+ \|", l)), len(lines))
    path.write_text("\n".join(want + lines[at:]) + "\n", encoding="utf-8")
    # The append-only id list: every number this ledger has ever carried, so a later run can prove nothing
    # fell out between drops. A count cannot do that - a count stays level while one row leaves and another
    # arrives - so the ids themselves are kept.
    here = pathlib.Path(__file__).resolve().parent
    ids_path = here / "ids-all.txt"
    ever = set()
    if ids_path.exists():
        ever = {int(x) for x in ids_path.read_text(encoding="utf-8").split() if x.isdigit()}
    now = set()
    for l in lines:
        m = re.match(r"^Q(\d+) \|", l)
        if m:
            now.add(int(m.group(1)))
    for name in ("closes.tsv", "folds.tsv"):
        f = here / name
        if f.exists():
            for l in f.read_text(encoding="utf-8").splitlines():
                if l and not l.startswith("#") and l.split("\t")[0].isdigit():
                    now.add(int(l.split("\t")[0]))
    ever |= now
    ids_path.write_text("\n".join(str(n) for n in sorted(ever)) + "\n", encoding="utf-8")


def main():
    stamp_header(AUDIT / "register-open.txt")
    open_rows = rows(AUDIT / "register-open.txt")
    closed = tsv("closes.tsv")
    folds = tsv("folds.tsv")
    base = baseline()
    full = sum(1 for f in closed if len(f) >= 6 and "unknown" not in f[1:6])
    basis = {}
    commits = {}
    for l in open_rows:
        f = [x.strip() for x in l.split("|")]
        st = f[2] if len(f) > 2 else "unknown@unknown"
        m = re.match(r"(\w+)@(\S+)", st)
        b, c = (m.group(1), m.group(2)) if m else ("unknown", "unknown")
        basis[b] = basis.get(b, 0) + 1
        commits[c] = commits.get(c, 0) + 1
    no_commit = commits.get("unknown", 0)
    basis_line = ", ".join("%d %s" % (n, b) for b, n in sorted(basis.items(), key=lambda x: -x[1]))
    top = [(c, n) for c, n in commits.items() if c != "unknown"]
    top.sort(key=lambda x: -x[1])
    out = []
    out.append("Qareen register")
    out.append("")
    out.append("Generated by `docs/AUDIT/gen_register.py` from the ledger under `docs/AUDIT/`.")
    out.append("Do not edit this page: a hand edit is a defect and `host/tests/check_register.py` refuses it.")
    # The ledger's header carries the rules the register is held to; the page is what a person opens, so it
    # carries them too. One source, two readers - the lines are copied, never retyped.
    _led = (AUDIT / "register-open.txt").read_text(encoding="utf-8").splitlines()
    _hdr = []
    for _l in _led:
        if re.match(r"^Q\d+ \|", _l):
            break
        _hdr.append(_l)
    _rules = [_l for _l in _hdr if _l.strip() and not _l.startswith("Qareen register")
              and not _l.startswith("measured at")]
    out.append("")
    out.append("The rules this register is held to, copied from the ledger's header:")
    out.extend(_rules)
    out.append("")
    out.append("- **open: %d** - a row is open when it has a line in `docs/AUDIT/register-open.txt`."
               % len(open_rows))
    out.append("  By the basis each row's own status field names: %s." % (basis_line or "unknown"))
    out.append("- **closed: %d** - a row is closed when it has a line in `docs/AUDIT/closes.tsv`. "
               "This is the count of rows closed since close statements began to be written in a form "
               "the seeder can read; it is not the count of every row ever closed." % len(closed))
    out.append("  %d of those %d carry all five fields (commit, check, assertion, command, tree sha); "
               "the rest carry what was recorded, and a field nobody recorded reads `unknown`."
               % (full, len(closed)))
    out.append("- **folded: %d** - a number that names no row of its own because its finding lives in "
               "another row. A fold is a fact about the finding, not a state of a row, so it is counted "
               "here and in neither of the two numbers above." % len(folds))
    out.append("- **named but untracked: %d** - Q-numbers cited in this tree with no ledger row. "
               "Not backfilled: a number leaves this list when a row is added for it, and every new "
               "citation needs a row in the same commit that adds it." % len(base))
    out.append("")
    out.append("What a measured row means: a row measured on a tree is a claim about that tree, not "
               "about HEAD. %d rows name no commit at all, and they are the re-measurement queue; it "
               "runs behind product work rather than ahead of it, and a row leaves it when it is "
               "measured again on a named tree." % no_commit)
    if top:
        out.append("The %d rows that name a commit are spread over %d trees; the two largest are %s. "
                   "A figure read from one of those rows is a figure about that tree."
                   % (sum(n for _, n in top), len(top),
                      " and ".join("`%s` (%d rows)" % (c, n) for c, n in top[:2])))
    out.append("")
    out.append("## Open rows")
    out.append("")
    out.extend(open_rows)
    out.append("")
    out.append("## Closed rows")
    out.append("")
    out.append("row | commit | check | assertion | command | tree_sha256 | source_pass")
    out.append("---|---|---|---|---|---|---")
    for f in sorted(closed, key=lambda f: int(f[0])):
        out.append(" | ".join(f[:7]))
    out.append("")
    out.append("## Folded rows")
    out.append("")
    out.append("row | folded into | date | reason")
    out.append("---|---|---|---")
    for f in sorted(folds, key=lambda f: int(f[0])):
        out.append(" | ".join(f[:4]))
    out.append("")
    out.append("## Named but untracked")
    out.append("")
    out.append(" ".join("Q%d" % n for n in sorted(base)) or "none")
    out.append("")
    text = "\n".join(out)
    if OUT.exists() and OUT.read_text(encoding="utf-8") == text:
        print("gen_register: docs/REGISTER.md is current (%d open, %d closed, %d folded, %d untracked)"
              % (len(open_rows), len(closed), len(folds), len(base)))
        return 0
    OUT.write_text(text, encoding="utf-8")
    print("gen_register: wrote docs/REGISTER.md (%d open, %d closed, %d folded, %d untracked)"
          % (len(open_rows), len(closed), len(folds), len(base)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
