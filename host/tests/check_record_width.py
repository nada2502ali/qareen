#!/usr/bin/env python3
"""The evidence record is formatted once, by the function that both measures and writes it.

Q370 closed/Q531 closed: hb_evidence_write measured the metadata with one snprintf(NULL, 0, ...) call and wrote it with another,
so the bound that exists to refuse an over-long record before anything is created measured a different string from
the one the card received - a 36-character gap at a7e2313 (filename against fname, a zero clock against the real
epoch, 0 against the monotonic millisecond), with the authoritative length check running after the artifact was
already renamed into place.

The fix is one formatter, meta_format(), that fills a caller's buffer and returns its length, so the bound and the
write are the same call. This checker holds that shape and nothing else: it counts the calls that format the record
(the only format in the tree carrying monotonic_ms) and fails when there is more than one, because a second
argument list is the defect and can drift again the next time a field is added. It also fails when it finds none,
because a checker that searches for a shape and finds nothing has learned nothing - the format may have moved and
this file would be green forever.

It cannot tell whether the single call passes the widest values; that is the suite's job, which records through the
real writer and reads back what landed.

Usage:
  python3 check_record_width.py [ROOT]          ROOT defaults to the repository this file lives in
  python3 check_record_width.py --selftest      proves the checker red on a record formatted twice, and on none
"""
import os
import re
import sys

MARK = "monotonic_ms"   # the metadata record is the only format in the tree that carries this field


def repo_root():
    return os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))


def format_sites(text):
    """The line number of every snprintf call whose format literal carries MARK."""
    sites = []
    for m in re.finditer(r"\bsnprintf\s*\(", text):
        # The format literal is the argument after the buffer and its size; a short scan is enough to
        # find whether this call's format is the record's, because the field name is in the literal.
        end = text.find(";", m.end())
        body = text[m.end():end if end != -1 else len(text)]
        if MARK in body:
            sites.append(text.count("\n", 0, m.start()) + 1)
    return sites


def verdict(text, where):
    """(ok, message) for one source text, so the selftest can judge variants of the real file."""
    sites = format_sites(text)
    if not sites:
        return False, ("%s: no call formats the record (no snprintf carrying %s) - this checker is blind, "
                       "the format may have moved" % (where, MARK))
    if len(sites) > 1:
        return False, ("%s: the record is formatted %d times, at lines %s - one function formats it into a "
                       "caller's buffer and returns its length, so the bound and the write cannot drift"
                       % (where, len(sites), ", ".join(str(s) for s in sites)))
    return True, "%s: the record is formatted once, at line %d, by the function that returns its length" % (
        where, sites[0])


def main(argv):
    if "--selftest" in argv:
        src = os.path.join(repo_root(), "components", "qareen", "src", "core", "hb_evidence.c")
        with open(src, encoding="utf-8") as f:
            real = f.read()
        cases = []
        cases.append(("the real file", real, True))
        cases.append(("a record formatted twice", real + '\nstatic int twice(char *o, size_t n)\n'
                      '{ return snprintf(o, n, "{\\"monotonic_ms\\":%llu}", 0ULL); }\n', False))
        cases.append(("a tree where the format moved", real.replace(MARK, "monotonic"), False))
        bad = 0
        for name, text, want in cases:
            ok, msg = verdict(text, name)
            print("  %-32s %s" % (name, "ok" if ok else "red"))
            if ok != want:
                bad += 1
                print("    expected %s: %s" % ("ok" if want else "red", msg))
        print("check_record_width selftest: %d cases, %d disagreed" % (len(cases), bad))
        return 1 if bad else 0

    root = argv[1] if len(argv) > 1 else repo_root()
    src = os.path.join(root, "components", "qareen", "src", "core", "hb_evidence.c")
    if not os.path.exists(src):
        print("check_record_width: no source at %s" % src)
        return 1
    with open(src, encoding="utf-8") as f:
        text = f.read()
    ok, msg = verdict(text, os.path.relpath(src, root))
    print("check_record_width: " + msg)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
