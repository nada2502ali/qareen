#!/usr/bin/env python3
"""Generate docs/REGISTER.md from the ledger under docs/AUDIT/.

The page is output, not writing. Every number on it is counted from a line in one of
three files, and a number that cannot be counted reads "unknown" rather than a figure:

  docs/AUDIT/register-open.txt   a row is OPEN when it has a line here
  docs/AUDIT/closes.tsv          a row is CLOSED when it has a line here
  docs/AUDIT/untracked-baseline.txt
                                 Q-numbers cited in the tree with no row anywhere

A close is a line in closes.tsv. The words used in any narrative - "closed",
"read-verified", "fixed as described" - have no effect on the count, which is why
three variants of that word produced three different wrong counts in one day.

Adding a row takes three commits, not two, and the refusal in the middle is not a bug:

  The number comes from `python3 docs/AUDIT/gen_register.py --next-id`, which reads every file that
  can hold one. Do not read register-open.txt for it: on 2026-12-20 a row was numbered Q858 from
  that file's last line while 858 to 873 had been filed as closes the night before, so the number
  was free in the one file somebody read and taken in the ledger.

  1. the row in register-open.txt (and its verdict in verdicts.txt), committed;
  2. the open-count line in register-open.txt's own header, which this script rewrites
     from the rows, committed;
  3. docs/REGISTER.md and docs/AUDIT/MANIFEST.txt, written here and committed.

Quote the numbers from this generator, never from a file you counted yourself. Every report this audit produced on the
morning of 2026-12-13 carried "1 untracked" because that figure was read off the baseline file's line count, while the
register's own count was 137 - one number, two readings, and the wrong one quoted for hours. And a count that changes
between two reports with no stated cause is itself a finding: say what moved it, or say you do not know. A number that
drifts while nobody asks why is the same defect as a check that cannot fail, one layer up.

The script rewrites that header before it checks whether the tree is clean, so on the
run after step 1 it refuses with "dirty tree: register-open.txt" and the file it names
is the header line it just corrected. Read the refusal as step 2, commit that line, and
run it again. Anyone who reads it as a broken tool loses an hour and some confidence in
the seal, which is the opposite of what the seal is for.
"""
import os
import pathlib
import re
import subprocess
import sys

AUDIT = pathlib.Path(__file__).resolve().parent

def _dest(name, in_place=None):
    """The directory QAREEN_AUDIT_OUT names, or the file's own path in the tree.

    The page is docs/REGISTER.md, one level up from this directory, and a name resolved beside this script would put it
    at docs/AUDIT/REGISTER.md - which is where the first version of this wrote it, while check_register compared
    docs/REGISTER.md and the old check never compared the bytes at all. See gen_verdicts.py for the variable."""
    d = os.environ.get("QAREEN_AUDIT_OUT")
    if d:
        return pathlib.Path(d) / name
    return in_place if in_place is not None else (AUDIT / name)


def _sealed():
    """Whether this run may write the seal: a run into a temporary directory is a comparison, not a regeneration."""
    return not os.environ.get("QAREEN_AUDIT_OUT")
ROOT = AUDIT.parents[1]
OUT = ROOT / "docs/REGISTER.md"


# The class this audit kept finding, listed by id so it reads as one defect rather than a dozen unrelated ones:
# a measurement that reports on something other than what it measured, or a pass it cannot fail. The reason is a
# judgement and is written here; the status beside each id is read from the ledger, so the section cannot drift
# from the rows it names.
INSTRUMENTS = [
    (490, "the reach field was a constant, so the layout gate could not tell a label a person can scroll to from one that is cut"),
    (494, "the baseline said it could only shrink, and nothing checked an entry whose page now draws the label whole"),
    (495, "T13 cannot tell content laid out above the panel top from content below the fold, though the record carries the geometry that separates them"),
    (496, "no frame is ever rendered at a non-zero page offset, so page_scroll has only ever been observed as a constant"),
    (498, "check_timefmt exits 0 having scanned nothing when it is run from the wrong directory"),
    (499, "three checkers pass with their subject deleted - 0 sources, 0 sites, absence proven in a tree with no source"),
    (500, "25 of 50 checkers cannot be pointed at another tree, so they cannot be tested for reading nothing"),
    (442, "gates that count their own input pass at zero - 0 of 0 suites, 0 apps, 0 tests, all exit 0"),
    (453, "the stale-binary gate refuses only when a .c file is newer, while its own comment promises any source it compiles"),
    (461, "the record carries two populations of drawn strings and the overlap rule reads one of them"),
    (456, "the header's storage tag is drawn and recorded with no string, so the record cannot testify it was drawn or what it said"),
    (414, "a close that asserted in prose the half no check could see, and was reopened for it"),
]


def rows(path):
    try:
        text = path.read_text(encoding="utf-8")
    except OSError:
        sys.exit("gen_register: cannot read %s" % path)
    return [l for l in text.splitlines() if re.match(r"^Q\d+ \|", l)]


def close_rows():
    try:
        text = (AUDIT / "closes.tsv").read_text(encoding="utf-8")
    except OSError:
        sys.exit("gen_register: cannot read closes.tsv")
    out = []
    for l in text.splitlines():
        if not l or l.startswith("#"):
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


HEADER = "measured at the tree sealed by MANIFEST.txt: %d open, counted from the rows below, never carried forward"


def write_header(count):
    """The second line of register-open.txt is a count about the rows below it, so it is written from them.

    It was typed by hand for the whole life of the ledger, and on 2026-12-10 it read 225 while the rows numbered 226 -
    the page, the header and a grep each said something different. A number beside its own rows is derived or it is a
    guess; this writes it, and check_register refuses a file whose header it had to correct."""
    p = AUDIT / "register-open.txt"
    text = p.read_text(encoding="utf-8")
    lines = text.splitlines()
    if len(lines) < 2:
        return None
    # The whole line is compared, not its prefix. A guard that rewrites only a line it recognises reports success on
    # input it did not read: the wording changed on 2026-12-20 and this function skipped the line, so the file kept the
    # old sentence and said nothing. The second line of this file is the header - there is nothing else it can be - so
    # it is written from the rows whenever it differs from them, whatever it currently says.
    want = HEADER % count
    if lines[1] == want:
        if os.environ.get("QAREEN_AUDIT_OUT"):
            # A comparison is against the file this generator would write, so it writes one even when the line it
            # carries is already right. check_register compared the tree against nothing when this file was absent and
            # read that as agreement, which is how a hand-typed header and a generator that skipped it were both green
            # at once; gen_verdicts.py writes its file on the same terms for the same reason.
            _dest("register-open.txt").write_text(text, encoding="utf-8")
        return None
    was = lines[1]
    lines[1] = want
    _dest("register-open.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return was


def reseal():
    """Write MANIFEST.txt, or leave it alone when this run is a comparison."""
    if not _sealed():
        print("gen_register: a comparison run does not reseal the drop")
        return 0
    return _reseal()


def _reseal():
    """Write MANIFEST.txt, because a drop is six files and their hashes and a written drop that is not resealed
    is half an artefact. This was a separate command somebody had to remember to run after this one, and the
    register was regenerated without it: the page and the ledger were correct and check_register stayed red,
    while the line every report quoted was this script's own count of rows (Q686)."""
    # A seal that names a commit the tree is not at is a seal nobody can check, and "remember to regenerate after the
    # commit" is a rule that gets broken the first time somebody is in a hurry - which is how the register gate went red
    # while the page and the ledger were both correct. A refusal is a rule that cannot be broken.
    st = subprocess.run(["git", "-C", str(ROOT), "status", "--porcelain"], capture_output=True, text=True)
    if st.returncode != 0:
        sys.stderr.write("gen_register: cannot read the tree's status, so the seal cannot be shown to describe a commit\n")
        return 1
    # The files this script and its seal write are not a dirty tree: refusing on them would make the check that runs
    # this script fail for the tree being exactly what the script produced. Anything else uncommitted is a refusal.
    OWN = {"docs/REGISTER.md", "docs/AUDIT/MANIFEST.txt", "docs/AUDIT/verdicts.txt"}
    dirty = [l[3:] for l in st.stdout.splitlines() if l[3:] not in OWN]
    if dirty:
        sys.stderr.write("gen_register: refusing to seal a dirty tree. Commit the rows first, then regenerate, so the six\n"
                         "hashes describe a commit a reader can fetch. Dirty files: %s\n"
                         % ", ".join(dirty[:6]))
        return 1
    r = subprocess.run([sys.executable, str(AUDIT / "gen_manifest.py")], capture_output=True, text=True)
    sys.stdout.write(r.stdout)
    if r.returncode != 0:
        sys.stderr.write(r.stderr)
        return 1
    return 0


def used_ids():
    """Every number this ledger has ever used, read from all four files that can hold one.

    The next row's number is not the highest in register-open.txt. That file ended at Q857 on 2026-12-20
    while Q858 to Q873 were closes filed the night before, so a row numbered from it was free in the one
    file somebody read and taken in the ledger - and the gate refused it, correctly, one commit later.
    A numbering rule that needs two files read is a rule that gets got wrong, so it is computed here.
    """
    ids = set()

    def add(m):
        if m:
            ids.add(int(m.group(1)))

    for line in (AUDIT / "register-open.txt").read_text(encoding="utf-8").splitlines():
        add(re.match(r"^Q(\d+) \|", line))
    for line in (AUDIT / "closes.tsv").read_text(encoding="utf-8").splitlines():
        add(re.match(r"^(\d+)\t", line))
    folds = AUDIT / "folds.tsv"
    if folds.exists():
        for line in folds.read_text(encoding="utf-8").splitlines():
            for field in line.split("\t")[:2]:
                add(re.match(r"^Q?(\d+)$", field.strip()))
    ever = AUDIT / "ids-all.txt"
    if ever.exists():
        for token in ever.read_text(encoding="utf-8").split():
            if token.isdigit():
                ids.add(int(token))
    return ids


def next_id():
    """The lowest number this ledger has not used. It used to say "which is the highest used plus one", and those
    are the same number only when the ledger has no gaps: with Q1..Q10 and Q12 used, the highest plus one is 13 and
    the lowest unused is 11. The ledger is append-only, so a gap means a row was withdrawn, and reusing its number
    would put two rows under one id in whatever still remembers the first."""
    used = used_ids()
    n = 1
    while n in used:
        n += 1
    return n


def main():
    if "--next-id" in sys.argv[1:]:
        print(next_id())
        return 0

    open_rows = rows(AUDIT / "register-open.txt")
    closed = close_rows()
    base = baseline()
    write_header(len(open_rows))
    open_ids = {int(l.split("|")[0].strip()[1:]) for l in open_rows}
    closed_ids = {int(f[0]) for f in closed}
    # The two totals on the page are two file counts, and the status map is built by writing closed over open, so a
    # row left in both files counted in both totals and read as closed with nothing refusing it. A row is open or it
    # is closed; the page says so, and this is the check that makes the sentence true.
    both = sorted(open_ids & closed_ids)
    if both:
        sys.exit("gen_register: %s in both register-open.txt and closes.tsv - a row is open or it is closed, and a "
                 "row in both counts twice and reads as closed" % ", ".join("Q%d" % n for n in both))
    full = sum(1 for f in closed if len(f) >= 6 and "unknown" not in f[1:6])
    out = []
    out.append("Qareen register")
    out.append("")
    out.append("Generated by `docs/AUDIT/gen_register.py` from the ledger under `docs/AUDIT/`.")
    out.append("Do not edit this page: a hand edit is a defect and `host/tests/check_register.py` refuses it.")
    out.append("")
    out.append("- **open: %d** - a row is open when it has a line in `docs/AUDIT/register-open.txt`."
               % len(open_rows))
    out.append("- **closed: %d** - a row is closed when it has a line in `docs/AUDIT/closes.tsv`. "
               "This is the count of rows closed since close statements began to be written in a form "
               "the seeder can read; it is not the count of every row ever closed." % len(closed))
    out.append("  %d of those %d carry all five fields (commit, check, assertion, command, tree sha); "
               "the rest carry what was recorded, and a field nobody recorded reads `unknown`."
               % (full, len(closed)))
    # The page says what it counts and what it does not. Fourteen audit items were fixed in code in one day across
    # twenty commits and this count moved by two rows, because the audit's items are not rows here: a reader who
    # takes the number for the state of the work concludes the tree is idle while it is being rebuilt. The line is
    # generated, so a hand edit to it is refused by check_register the same way a hand edit to the counts is.
    out.append("- **what this count is:** the register's own. A row is a claim about the tree; work that ships "
               "without a row does not move this number, so it is not the state of the work.")
    out.append("- **what a close has to cover:** the close statement is a claim about behaviour and takes the same "
               "evidence as the finding. The token-reveal row closed saying the reveal \"re-masks on leaving\" and no line "
               "cleared it, so it is open again, and another row stayed open for four commits after its offender was gone. A "
               "close that proves the half a static checker can see and asserts the other half in prose is not a "
               "close - it is a wish with a command beside it. And a check that could catch the behaviour has to be shown red by "
               "removing the thing it guards, on a real run: the settings-reveal reset carries HB_SETTINGS_KEEP_REVEAL so "
               "host/render/token_proof.sh can drive the same flow with the reset disabled and require the token to "
               "appear, which is the difference between a check and a second wish.")
    out.append("- **named but untracked: %d** - Q-numbers cited in this tree with no ledger row. "
               "Not backfilled: a number leaves this list when a row is added for it, and every new "
               "citation needs a row in the same commit that adds it." % len(base))
    status = {}
    for l in open_rows:
        f = [x.strip() for x in l.split("|")]
        status[int(f[0][1:])] = "%s, %s" % (f[1], f[2])
    for f in closed:
        status[int(f[0])] = "closed at %s" % f[1]
    out.append("")
    out.append("## Instrument defects - one class, %d rows" % len(INSTRUMENTS))
    out.append("")
    out.append("Every one of these is a measurement that reports on something other than what it measured, or a pass "
               "it cannot fail. They are one defect wearing different coats, which is why they are listed together "
               "rather than scattered through the rows below.")
    out.append("")
    for rid, why in INSTRUMENTS:
        st = status.get(rid, "no row")
        # A closed row's Q-number is not printed here. A number in this tree is a citation, and
        # check_citations counts every one as a promise that the row is still held; this section is
        # history - the instrument that was wrong and what closed it - so a closed entry names the
        # finding and the commit and not the id.
        head = "" if st.startswith("closed") else "**Q%d** " % rid
        out.append("- %s(%s) - %s" % (head, st, why))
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
    out.append("## Named but untracked")
    out.append("")
    out.append(" ".join("Q%d" % n for n in sorted(base)) or "none")
    out.append("")
    text = "\n".join(out)
    if OUT.exists() and OUT.read_text(encoding="utf-8") == text:
        print("gen_register: docs/REGISTER.md is current (%d open, %d closed, %d untracked)"
              % (len(open_rows), len(closed), len(base)))
        return reseal()
    _dest("REGISTER.md", OUT).write_text(text, encoding="utf-8")
    print("gen_register: wrote docs/REGISTER.md (%d open, %d closed, %d untracked)"
          % (len(open_rows), len(closed), len(base)))
    return reseal()


if __name__ == "__main__":
    sys.exit(main())
