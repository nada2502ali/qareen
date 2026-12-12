#!/usr/bin/env python3
"""What the gate runner prints about a failure cannot change what it decides about one.

The runner printed one line per gate - the gate's last - and a failing suite inside a nested make printed
"make[1]: *** [Makefile:289: suites] Error 2" with the compiler's message nowhere in the log. So a red in
CI named its verdict and dropped its reason (Q806). It now prints the failing gate's own words: the lines
around the first failure marker, the tail with the count of what it dropped, then the command and its exit
code.

Changing the instrument that produces every number in this project is the one change that needs its own
check, so this runs the same three gates twice - once explaining failures, once with --quiet-explain - and
requires the verdicts to be identical. A population with only greens would not prove that, so the subset
includes a gate that fails in this tree (device-compile, which refuses with no device build).
"""
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2]).resolve()
RUNNER = ROOT / "host/tools/gates/run.py"
SUBSET = "empty,fonts,selftest-fail"  # selftest-fail is added by the runner when QAREEN_GATES_SELFTEST is set
VERDICT = re.compile(r"^gate (\S+)\s+(green|FAILED|QUARANTINED|UNRUN)\b", re.M)


def verdicts(extra):
    env = dict(os.environ, QAREEN_GATES_SELFTEST="1")
    r = subprocess.run([sys.executable, str(RUNNER), "--only", SUBSET] + extra,
                       capture_output=True, text=True, cwd=str(ROOT), env=env)
    out = r.stdout + r.stderr
    got = {m.group(1): m.group(2) for m in VERDICT.finditer(out)}
    return got, out


def main():
    loud, loud_text = verdicts([])
    quiet, quiet_text = verdicts(["--quiet-explain"])
    bad = 0
    if not loud or not quiet:
        print("check_gate_explain: no verdict line was printed, so there is nothing to compare")
        return 1
    if loud != quiet:
        bad = 1
        only_loud = {k: v for k, v in loud.items() if quiet.get(k) != v}
        print("check_gate_explain: the verdicts depend on the printing: %s" % only_loud)
    states = set(loud.values())
    if "FAILED" not in states:
        bad = 1
        print("check_gate_explain: no gate in %s fails in this tree, so an identical verdict set would not show "
              "that a failure is still reported as one" % SUBSET)
    if "green" not in states:
        bad = 1
        print("check_gate_explain: no gate in %s is green, so the comparison has no passing side" % SUBSET)
    failed = [n for n, s in loud.items() if s == "FAILED"]
    if failed:
        for name in failed:
            if ("%s failed (exit" % name) not in loud_text:
                bad = 1
                print("check_gate_explain: %s failed and the runner printed no explanation for it" % name)
            if ("%s failed (exit" % name) in quiet_text:
                bad = 1
                print("check_gate_explain: --quiet-explain still printed an explanation for %s" % name)
    print("check_gate_explain: %d verdict(s) identical with and without the explanation, %d failed gate(s) "
          "explained in one and not the other, %d problem(s)"
          % (len(loud), len(failed), bad))
    return bad


if __name__ == "__main__":
    sys.exit(main())
