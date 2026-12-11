#!/usr/bin/env python3
"""Close a register row: all of it lands, or none of it does.

A close is one fact written into three files that only mean the same thing together:
docs/AUDIT/closes.tsv gains a row, and docs/AUDIT/register-open.txt and docs/AUDIT/verdicts.txt
each lose one. A tree where only some of that happened says two things at once.

On 2026-12-11 a script did it by writing each file as it went. Its second row was already in
closes.tsv as an earlier draft, so an assertion stopped it after register-open.txt had been
rewritten and before the new close was written, and the commit message still said the row was
closed. For one commit the open register had lost a row that no close named, and the close of the
other row still carried the draft's words. check_register said all of that in its output; the
report read its last line and called it green. The script's intent was the wrong source for what
the tree held, which is the same defect as a check that remembers a word instead of asking for it
(Q798).

So nothing here is written until every new file's text has been built in memory and every
assertion has been made against that built text. Then each file is replaced through a temporary in
its own directory, and if a replace fails the files already replaced are put back from the bytes
read at the start. Finally all three are read again from disk and the script prints what it found
there: a claim about a file is worth the read that follows the write, not the intention that
precedes it.

    python3 docs/AUDIT/close_row.py --row-file /tmp/row.tsv
    python3 docs/AUDIT/close_row.py --row-file /tmp/row.tsv --replace
    python3 docs/AUDIT/close_row.py --row-file /tmp/new.tsv --new
    python3 docs/AUDIT/close_row.py --selftest

The row is one line, eight tab-separated fields, the same shape closes.tsv holds: number, commit,
finding, fix, proof, unknown, unknown, proof word. --replace rewrites the row that is already
there, which is what a close whose first draft was written from a partial reading needs.
"""
import argparse
import os
import pathlib
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
FILES = ("closes.tsv", "register-open.txt", "verdicts.txt")
MARKERS = ("fixed:", "already-gone + guard:")
PROOF_WORDS = ("rule", "frame", "read", "none")


class Refused(Exception):
    """Nothing was written, and this is why."""


def read_all(audit):
    missing = [n for n in FILES if not (audit / n).exists()]
    if missing:
        raise Refused("%s: %s not found, so this is not a register"
                      % (audit, ", ".join(missing)))
    return {n: (audit / n).read_text(encoding="utf-8") for n in FILES}


def has_close(text, num):
    return ("\n%s\t" % num) in ("\n" + text)


def rows_of(text, num):
    """How many rows this number has in a file whose rows begin with the number and a pipe."""
    return sum(1 for l in text.splitlines() if l.startswith("Q%s |" % num))


def plan(audit, row, replace=False, new=False, before=None):
    """The three files as they would be after the close, or a Refused that names what stopped it.

    Every assertion is made against the built text rather than against the files, so a plan that
    fails cannot have changed anything: it is a dict of strings that nobody has written.
    """
    before = before if before is not None else read_all(audit)
    row = row.rstrip("\n")
    fields = row.split("\t")
    if len(fields) != 8:
        raise Refused("a close row has 8 tab-separated fields (number, commit, finding, fix, proof, "
                      "unknown, unknown, proof word); this one has %d" % len(fields))
    num = fields[0].strip()
    if not num.isdigit():
        raise Refused("the first field is the number and %r is not one" % fields[0])
    marker = fields[3]
    if not marker.startswith(MARKERS):
        raise Refused("the fix column of a close begins 'fixed:' or 'already-gone + guard:', so the "
                      "row says whether the defect was fixed or already gone; this one begins %r"
                      % marker[:40])
    if fields[7].strip() not in PROOF_WORDS:
        raise Refused("the proof word is one of %s; this row says %r"
                      % (", ".join(PROOF_WORDS), fields[7].strip()))

    closed_already = has_close(before["closes.tsv"], num)
    open_rows = rows_of(before["register-open.txt"], num)
    verdict_rows = rows_of(before["verdicts.txt"], num)

    if closed_already and not replace:
        raise Refused("Q%s already has a close row, and two rows for one number are two answers to one "
                      "question. --replace rewrites the row that is there." % num)
    if new and (closed_already or open_rows or verdict_rows):
        raise Refused("--new says Q%s is not in this ledger yet, and it is: %d close row(s), %d open row(s), "
                      "%d verdict row(s). Drop --new to close a row that is there." % (num, 1 if closed_already else 0, open_rows, verdict_rows))
    if not new and not closed_already and not open_rows and not verdict_rows:
        raise Refused("Q%s has no close row and no open row, so there is nothing to close: the number "
                      "is not in this ledger. --new files it and closes it in one commit." % num)
    if open_rows != verdict_rows:
        raise Refused("Q%s is in %d open rows and %d verdict rows, and those two files must carry the "
                      "same set - close the disagreement before closing the row"
                      % (num, open_rows, verdict_rows))

    after = dict(before)
    if closed_already:
        lines = after["closes.tsv"].splitlines()
        after["closes.tsv"] = "\n".join(row if l.startswith(num + "\t") else l for l in lines) + "\n"
    else:
        after["closes.tsv"] = after["closes.tsv"].rstrip("\n") + "\n" + row + "\n"

    for name in ("register-open.txt", "verdicts.txt"):
        lines = after[name].splitlines()
        kept = [l for l in lines if not l.startswith("Q%s |" % num)]
        after[name] = "\n".join(kept) + ("\n" if kept else "")

    # The built text is what the claims are checked against: a plan that does not say what it claims
    # is refused here, while it is still only a string.
    if not has_close(after["closes.tsv"], num):
        raise Refused("the built closes.tsv does not carry the row, so the plan does not say what it "
                      "would claim - refused before anything was written")
    if rows_of(after["register-open.txt"], num) or rows_of(after["verdicts.txt"], num):
        raise Refused("the built register still carries Q%s, so the three files would disagree" % num)
    if len(after["closes.tsv"].splitlines()) != len(before["closes.tsv"].splitlines()) + (0 if closed_already else 1):
        raise Refused("the built closes.tsv is not the old one plus this row: something else changed "
                      "while the plan was made")
    return after


def write_all(audit, before, after, replace_file=os.replace):
    """Replace each changed file, and put back the ones already replaced if one of them fails."""
    done = []
    for name in FILES:
        if before[name] == after[name]:
            continue
        fd, tmp = tempfile.mkstemp(dir=str(audit), prefix=".close_row.")
        try:
            with os.fdopen(fd, "w", encoding="utf-8") as f:
                f.write(after[name])
            replace_file(tmp, str(audit / name))
        except OSError as e:
            try:
                os.unlink(tmp)
            except OSError:
                pass
            for back in done:
                fd2, tmp2 = tempfile.mkstemp(dir=str(audit), prefix=".close_row.")
                with os.fdopen(fd2, "w", encoding="utf-8") as f2:
                    f2.write(before[back])
                os.replace(tmp2, str(audit / back))
            raise Refused("writing %s failed (%s); the %d file(s) already written were put back from the "
                          "bytes read at the start, so this close landed nowhere" % (name, e, len(done)))
        done.append(name)
    return done


def verify(audit, after):
    now = read_all(audit)
    for name in FILES:
        if now[name] != after[name]:
            raise Refused("%s does not hold what was written - a claim about a file is the read that "
                          "follows the write" % name)
    return now


def close(audit, row, replace=False, new=False):
    before = read_all(audit)
    after = plan(audit, row, replace=replace, new=new, before=before)
    num = row.split("\t")[0].strip()
    write_all(audit, before, after)
    now = verify(audit, after)
    print("close_row: Q%s is in closes.tsv, %d rows left in register-open.txt, %d in verdicts.txt, "
          "verified by re-reading all three files"
          % (num, rows_of(now["register-open.txt"], num), rows_of(now["verdicts.txt"], num)))


def selftest():
    """Prove the property on a copy: a refused close, and a write that fails partway, change nothing."""
    import shutil
    cases = []
    tmp = tempfile.mkdtemp(prefix="close_row_selftest.")
    try:
        audit = pathlib.Path(tmp)
        seed = {
            "closes.tsv": "900\tdeadbeef\tfirst row\tfixed: it\tproof\tunknown\tunknown\tread\n",
            "register-open.txt": "Q901 | open | measured@deadbeef | read | a row to close\n"
                                 "Q902 | open | measured@deadbeef | read | another\n",
            "verdicts.txt": "Q901 | open | size | a row to close\nQ902 | open | size | another\n",
        }
        for n, t in seed.items():
            (audit / n).write_text(t, encoding="utf-8")
        row = "901\tdeadbeef\tthe finding\tfixed: the fix\tthe proof\tunknown\tunknown\trule"

        # 1. A close that is allowed changes all three files and says the same thing in each.
        close(audit, row)
        state = read_all(audit)
        cases.append(("the close lands in all three files",
                      has_close(state["closes.tsv"], "901")
                      and rows_of(state["register-open.txt"], "901") == 0
                      and rows_of(state["verdicts.txt"], "901") == 0))

        # 2. A second close of the same number, without --replace, is refused and changes nothing.
        before = read_all(audit)
        try:
            close(audit, row)
            refused = False
        except Refused:
            refused = True
        cases.append(("a refused close leaves every file byte-identical",
                      refused and read_all(audit) == before))

        # 3. A write that fails after the first file leaves every file byte-identical.
        (audit / "closes.tsv").write_text(seed["closes.tsv"], encoding="utf-8")
        (audit / "register-open.txt").write_text(seed["register-open.txt"], encoding="utf-8")
        (audit / "verdicts.txt").write_text(seed["verdicts.txt"], encoding="utf-8")
        before = read_all(audit)
        calls = []

        def flaky(src, dst):
            calls.append(dst)
            if len(calls) == 2:
                raise OSError("injected: the second replace fails")
            os.replace(src, dst)

        after = plan(audit, row, before=before)
        try:
            write_all(audit, before, after, replace_file=flaky)
            refused = False
        except Refused:
            refused = True
        cases.append(("a write that fails partway leaves every file byte-identical",
                      refused and read_all(audit) == before))

        # 5. A number the ledger has never held is filed and closed with --new, and refused without it.
        before = read_all(audit)
        try:
            close(audit, "903" + row[len("901"):])
            refused = False
        except Refused:
            refused = True
        cases.append(("a number the ledger has never held is refused without --new",
                      refused and read_all(audit) == before))
        new_row = "903" + row[len("901"):]
        close(audit, new_row, new=True)
        state = read_all(audit)
        cases.append(("--new files it in closes.tsv and touches no other file",
                      has_close(state["closes.tsv"], "903")
                      and state["register-open.txt"] == before["register-open.txt"]
                      and state["verdicts.txt"] == before["verdicts.txt"]))

        # 4. A row whose fix column does not say fixed or already-gone is refused before any write.
        before = read_all(audit)
        try:
            close(audit, row.replace("\tfixed: the fix\t", "\tnot fixed: a draft\t"))
            refused = False
        except Refused:
            refused = True
        cases.append(("a row that does not say whether it was fixed is refused, nothing written",
                      refused and read_all(audit) == before))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    failed = [n for n, ok in cases if not ok]
    for n, ok in cases:
        print("close_row selftest: %s %s" % ("ok  " if ok else "FAIL", n))
    print("close_row selftest: %d of %d, %d failed" % (len(cases) - len(failed), len(cases), len(failed)))
    return 1 if failed else 0


def main():
    ap = argparse.ArgumentParser(description="Close a register row: all of it, or none of it.")
    ap.add_argument("--row-file", help="one line, eight tab-separated fields")
    ap.add_argument("--new", action="store_true",
                    help="the number is not in the ledger yet: this commit files it and closes it")
    ap.add_argument("--replace", action="store_true",
                    help="rewrite the close row that is already there instead of refusing")
    ap.add_argument("--audit-dir", default=str(HERE))
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    if not a.row_file:
        ap.error("--row-file or --selftest")
    row = pathlib.Path(a.row_file).read_text(encoding="utf-8")
    lines = [l for l in row.splitlines() if l.strip()]
    if len(lines) != 1:
        print("close_row: --row-file holds %d non-empty lines, and a close is one row" % len(lines))
        return 1
    try:
        close(pathlib.Path(a.audit_dir), lines[0], replace=a.replace, new=a.new)
    except Refused as e:
        print("close_row: nothing was written: %s" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
