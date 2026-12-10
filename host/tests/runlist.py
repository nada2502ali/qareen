#!/usr/bin/env python3
"""Print the suites `make tests` should run: every test_*.c that is not excluded.

One owner for the list. check_tests.py uses the same function, so the runner and
the gate cannot disagree about what a suite is.
"""
import pathlib, re, sys

HERE = pathlib.Path(__file__).resolve().parent
EXCL = HERE / "excluded.txt"

def excluded():
    rows = {}
    if EXCL.exists():
        for line in EXCL.read_text().splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name, sep, why = line.partition("  ")
            # A bare name is a suite that silently does not run.
            if not sep or not why.strip():
                raise SystemExit(
                    "excluded.txt: %r has no reason. Every exclusion must say why it "
                    "does not run; a bare name is a suite that silently never runs, and "
                    "the summary would still count it as excluded with a reason (Q107)."
                    % line)
            rows[name.strip()] = why.strip()
    return rows

def suites():
    exc = excluded()
    return sorted(p.name for p in HERE.glob("test_*.c") if p.name not in exc)

# A suite parked red on purpose is not a stub: it is the failing evidence for an open register
# row, kept out of the run so a red gate set cannot be pushed. That is only honest if every run
# says so, with the row it proves and its state, in the summary - otherwise a green set reads as
# a green tree and the parked suite disappears (Q669).
RED_ON_PURPOSE = re.compile(r"^RED ON PURPOSE\s+(?P<row>[A-Z]+[0-9]+)\s+(?P<label>[^:]+?)\s*:")

def red_exclusions():
    out = []
    for name, why in sorted(excluded().items()):
        m = RED_ON_PURPOSE.match(why)
        if not m:
            continue
        if not (HERE / name).exists():
            raise SystemExit(
                "excluded.txt: %r is parked red but there is no such file. A parked suite that "
                "no longer exists is a summary line claiming evidence that is not in the tree."
                % name)
        out.append({"file": name, "row": m.group("row"), "label": m.group("label")})
    return out

def summary_lines():
    """The last lines of a suite run: what did not run, and in what state.

    The red line comes last on purpose. It is the one a reader must not miss, and the
    end of a run is where a green summary is read.
    """
    red = red_exclusions()
    lines = []
    parked = {r["file"] for r in red}
    others = [n for n in sorted(excluded()) if n not in parked]
    if others:
        lines.append("tests: %d excluded that is not a suite and not red: %s"
                     % (len(others), ", ".join(others)))
    if red:
        lines.append("tests: the line below is a suite that fails on this tree by design; a green set "
                     "here is green over the suites that ran, not over the tree")
        lines.append("tests: %d excluded: %s" % (
            len(red), "; ".join("%s %s, RED" % (r["row"], r["label"]) for r in red)))
    else:
        lines.append("tests: 0 excluded: no suite is parked red")
    return lines

if __name__ == "__main__":
    if sys.argv[1:] == ["--excluded-summary"]:
        for line in summary_lines():
            print(line)
    elif sys.argv[1:] == ["--files"]:
        for name in suites():
            print(HERE / name)
    else:
        print(len(suites()))
