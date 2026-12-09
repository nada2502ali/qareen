#!/usr/bin/env python3
"""Item 12: the numbers a live-status page quotes about now, checked against the tree.

A live-status page is one a person reads to learn what the tree does now. A record - DECISIONS.md, a
closed queue row, a review - is not on this list and is never rewritten: its numbers are claims about
the day they were written, and correcting them to match HEAD would destroy the record.

  python3 host/tests/gen_docs_counts.py --check    fail when a quoted number disagrees with the tree
  python3 host/tests/gen_docs_counts.py --write    rewrite the quoted numbers (never run by a gate)

Each entry is one sentence in one page, matched by a pattern with one capture group, and the value it
must equal. A number no derivation can reach does not belong on the page: it is removed rather than
hand-kept, which is why the sweep's frame count is not here (it is a property of a run, not of the tree)
and the page says "every board the manifests declare" instead.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
HERE = pathlib.Path(__file__).resolve().parent


def suites():
    """The suites `make tests` runs, from the runner's own list - not from a count in a page."""
    sys.path.insert(0, str(HERE))
    import runlist
    return str(len(runlist.suites()))


def gates():
    """The gates in the fast set, from the Makefile's own list."""
    mk = (ROOT / "host" / "render" / "Makefile").read_text()
    m = re.search(r"^GATES :=\s*\\\n(.*?)^\S", mk, re.S | re.M)
    if not m:
        raise SystemExit("gen_docs_counts: no GATES list in the Makefile")
    return str(len(re.findall(r"^\s+[a-z0-9-]+=", m.group(1), re.M)))


VALUES = {
    "suites": suites,
    "gates": gates,
}

# page -> [(pattern with one capture group, value name, what the sentence is about)]
PAGES = {
    "docs/GATES.md": [
        (r"tests: (\d+) of (\d+) suites ran", "suites", "the suites make tests runs"),
    ],
}


def check(write=False, pages=None, values=None):
    pages = PAGES if pages is None else pages
    values = VALUES if values is None else values
    bad = []
    fixed = 0
    for page, rows in sorted(pages.items()):
        path = ROOT / page
        if not path.exists():
            bad.append("%s: named in the table and not in the tree" % page)
            continue
        text = path.read_text()
        new = text
        for pattern, name, what in rows:
            try:
                want = values[name]()
            except SystemExit as e:
                bad.append("%s: %s" % (page, e))
                continue
            m = re.search(pattern, new)
            if not m:
                bad.append("%s: the sentence about %s is not on the page (pattern %r)"
                           % (page, what, pattern))
                continue
            # A sentence like "17 of 17 suites" carries the same number twice, and both have to move:
            # rewriting only the first leaves "62 of 17", which is a worse page than the one it replaced.
            groups = [i for i in range(1, len(m.groups()) + 1)]
            wrong = [(i, m.group(i)) for i in groups if m.group(i) != want]
            if not wrong:
                continue
            if write:
                for i in reversed(groups):
                    new = new[:m.start(i)] + want + new[m.end(i):]
                fixed += 1
            else:
                bad.append("%s: says %s %s, the tree says %s"
                           % (page, what, " and ".join(g for _i, g in wrong), want))
        if write and new != text:
            path.write_text(new)
    for b in bad:
        print("gen_docs_counts: " + b)
    if bad:
        print("gen_docs_counts: %d number(s) on a status page disagree with the tree" % len(bad))
        return 1
    if write:
        print("gen_docs_counts: rewrote %d number(s)" % fixed)
    else:
        print("gen_docs_counts: %d page(s), every quoted number matches the tree" % len(pages))
    return 0


def selftest():
    import tempfile
    global ROOT
    cases = []

    def page_tree(text):
        d = pathlib.Path(tempfile.mkdtemp())
        (d / "docs").mkdir()
        (d / "docs" / "G.md").write_text(text)
        return d

    saved_root = ROOT
    try:
        # 1. a page whose number matches passes
        ROOT = page_tree("tests: 62 of 62 suites ran, 0 failed\n")
        pages = {"docs/G.md": [(r"tests: (\d+) of (\d+) suites ran", "suites", "suites")]}
        values = {"suites": lambda: "62"}
        cases.append(("match", check(pages=pages, values=values), 0))
        # 2. a page whose number drifted fails
        ROOT = page_tree("tests: 17 of 17 suites ran, 0 failed\n")
        cases.append(("drift", check(pages=pages, values=values), 1))
        # 3. the sentence missing entirely fails: an absent number is not a passing page
        ROOT = page_tree("nothing about suites here\n")
        cases.append(("missing", check(pages=pages, values=values), 1))
        # 4. a page named in the table but absent from the tree fails
        pages2 = {"docs/gone.md": [(r"x (\d+)", "suites", "x")]}
        ROOT = page_tree("tests: 62 of 62 suites ran\n")
        cases.append(("no-page", check(pages=pages2, values=values), 1))
        # 5. --write repairs the page
        ROOT = page_tree("tests: 17 of 17 suites ran, 0 failed\n")
        rc = check(write=True, pages=pages, values=values)
        got = (ROOT / "docs" / "G.md").read_text()
        cases.append(("write", 0 if (rc == 0 and "tests: 62 of 62" in got) else 1, 0))
    finally:
        ROOT = saved_root
    bad = 0
    for name, got, want in cases:
        if got != want:
            print("gen_docs_counts selftest: %s expected %d, got %d" % (name, want, got))
            bad += 1
    if bad:
        print("gen_docs_counts selftest: %d of %d case(s) wrong" % (bad, len(cases)))
        return 1
    print("gen_docs_counts selftest: %d of %d cases judged as they must be" % (len(cases), len(cases)))
    return 0


if __name__ == "__main__":
    if "--selftest" in sys.argv:
        sys.exit(selftest())
    sys.exit(check(write="--write" in sys.argv))
