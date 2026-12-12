#!/usr/bin/env python3
"""The annotation channel reserves its first slot for the line that says what the step measured.

Q800 built .github/ci/failure-summary.sh so a red run could be read from outside the web UI. It capped the failure
markers it emitted at four, taken in the order they appeared in one log - the newest one - and the host step runs five
targets, each writing its own log. So on the run at f1f6720a the annotations carried seven applayer failures and not
the gate set's own line, "FAILED: gates: 116 in the set ... READ 116 of 116 ... 2 UNRUN", which lived in the tests
target's log and described the whole step. The cap hid the reading, not a detail.

This check holds both directions, because the absence case is the one that protects against a silent drop:

  present   a gate line in an older log is emitted as the FIRST annotation, naming the step it came from
  absent    no gate line in any log produces the "did not reach the line" sentence, in that same first slot
  space     the per-target reasons still get annotations around it, and the total stays inside the ten the channel keeps

The fixture's numbers are deliberately impossible - a three-gate set, exit 42, a peak of 7 MB, a tree named ffffffff.
A fixture carrying plausible diagnostic numbers is worse than one carrying obviously fake ones: the next reader has no
way to tell it from a measurement, and "which of these numbers came from a run" is exactly the question this repository
has spent the day learning to ask. The fixture proves the line survives; it is not a run.

  python3 host/tests/check_annotation_reserve.py
  python3 host/tests/check_annotation_reserve.py --script /tmp/old-failure-summary.sh --log-dir /tmp
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
DEFAULT_SCRIPT = ROOT / ".github" / "ci" / "failure-summary.sh"

# The one line that describes the whole step. Every number in it is impossible on purpose - see the docstring.
GATE_LINE = ("FAILED: gates: 3 in the set, at tree ffffffff; READ 3 of 3; 1 green, 1 failed, 0 quarantined, "
             "1 UNRUN, 0 not reached - UNRUN: fixture-gate (exit 42, peak 7 MB)")

QUIET_LOG = """$ cd host/render && make applayer
applayer: 6 cases, 26 checks, 0 failed
"""

TARGET_LOG = """$ cd host/render && make applayer
FAIL a fixture case: press 1 state is 'REFUSED', want 'DRIVEN'
FAIL a fixture case: press 1 footer is 'fixture footer', want 'another footer'
FAIL a second fixture case: press 1 state is 'REFUSED', want 'DRIVEN'
FAIL a second fixture case: the level row read ['0','0','0'], want ['0','1','0']
FAIL a third fixture case: press 2 state is 'REFUSED', want 'DRIVEN'
FAIL a third fixture case: press 2 footer is 'fixture footer', want 'another footer'
FAIL a fourth fixture case: press 1 state is 'REFUSED', want 'DRIVEN'
applayer: 4 cases, 9 checks, 7 failed
make: *** [Makefile:540: applayer] Error 1
"""


def write_fixtures(log_dir, with_gate_line, markers=True):
    log_dir.mkdir(parents=True, exist_ok=True)
    for f in list(log_dir.glob("ci-*")):
        f.unlink()
    # The target log is written last so it is the newest, which is the condition that used to decide everything.
    if with_gate_line:
        tests = log_dir / "ci-tests.log"
        tests.write_text("$ cd host/render && make tests\n" + GATE_LINE + "\nmake: *** [Makefile:333: tests] Error 1\n")
        (log_dir / "ci-tests.rc").write_text("2\n")
        old = os.path.getmtime(tests) - 120
    (log_dir / "ci-target-applayer.log").write_text(TARGET_LOG if markers else QUIET_LOG)
    (log_dir / "ci-target-applayer.rc").write_text("2\n")
    if with_gate_line:
        os.utime(tests, (old, old))


def run_script(script, log_dir):
    summary = log_dir / "summary.md"
    if summary.exists():
        summary.unlink()
    env = dict(os.environ)
    env["CI_LOG_DIR"] = str(log_dir)
    env["GITHUB_STEP_SUMMARY"] = str(summary)
    r = subprocess.run(["bash", str(script)], capture_output=True, text=True, env=env)
    ann = [ln for ln in r.stdout.splitlines() if ln.startswith("::error::")]
    return ann, r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--script", default=str(DEFAULT_SCRIPT))
    ap.add_argument("--log-dir", default=None, help="where the fixtures go; the default is a fresh temp directory")
    a = ap.parse_args()

    own_dir = a.log_dir is None
    log_dir = pathlib.Path(a.log_dir) if a.log_dir else pathlib.Path(tempfile.mkdtemp(prefix="ann-reserve-"))
    script = pathlib.Path(a.script)
    if not script.exists():
        print("FAIL the failure summary script is not at %s" % script)
        return 1

    checks = 0
    failures = 0

    def ok(cond, sentence):
        nonlocal checks, failures
        checks += 1
        if not cond:
            failures += 1
            print("FAIL " + sentence)

    try:
        # Direction one: present, and first.
        write_fixtures(log_dir, with_gate_line=True)
        ann, r = run_script(script, log_dir)
        if not ann:
            print("FAIL the script emitted no annotations at all over the fixtures\n%s%s" % (r.stdout[-800:], r.stderr[-800:]))
            return 1
        ok("READ 3 of 3" in ann[0], "the first annotation does not carry the gate line; it reads %r" % ann[0][:200])
        ok("exit 42" in ann[0] and "peak 7 MB" in ann[0],
           "the first annotation dropped part of the gate line: %r" % ann[0][:300])
        ok(sum("READ 3 of 3" in ln for ln in ann) == 1,
           "the gate line appears in %d annotations, want exactly 1" % sum("READ 3 of 3" in ln for ln in ann))
        ok(any("FAIL a fixture case" in ln for ln in ann),
           "the per-target reasons got no annotation at all, so the reservation took the space instead of sharing it")
        ok(len(ann) <= 10, "the script emitted %d annotations, and the channel keeps 10" % len(ann))

        # Direction two: absent, and said so in the same slot.
        write_fixtures(log_dir, with_gate_line=False)
        ann2, _ = run_script(script, log_dir)
        if not ann2:
            print("FAIL the script emitted no annotations at all over the fixtures without a gate line")
            return 1
        ok("no gate summary line" in ann2[0],
           "with no gate line in any log the first annotation does not say so; it reads %r" % ann2[0][:200])
        ok("did not reach" in ann2[0],
           "the absence annotation does not distinguish 'never reached the line' from 'the line was dropped': %r" % ann2[0][:200])
        # Direction three: a failing command that printed no marker says so, instead of "3 shown at most, out of 0".
        write_fixtures(log_dir, with_gate_line=True, markers=False)
        ann3, _ = run_script(script, log_dir)
        ok(any("no failure-marker lines" in ln for ln in ann3),
           "a failing command with no marker lines does not get the zero sentence; annotations were %r"
           % [ln[:120] for ln in ann3])
        ok(not any("out of 0 in" in ln for ln in ann3),
           "the count line still contradicts itself: %r" % [ln[:160] for ln in ann3 if "out of 0" in ln])
    finally:
        if own_dir:
            shutil.rmtree(log_dir, ignore_errors=True)

    print("annotation-reserve: %d checks, %d failed" % (checks, failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
