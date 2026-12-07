#!/usr/bin/env python3
"""Assert what an app's screen says, not what the state variable behind it holds.

The app layer had no host coverage: every render suite was core-level, and on every
board the fake HAL left no claimable pin, so app_gpio built its "no free pin" page and
its Drive and Read callbacks could not be entered at all. That is the cheapest
explanation for Q80 (a refused drive still printed "Level 1") and Q81 (a failed read
printed a level of 0) reaching the tip.

Each case presses one or more option rows through ./render appcall and reads the frame
back after each press. A case that asserts "the row did not change" is only worth
something if another case shows the row can change, so the third case is the control.

Every case here was checked against the defect it guards: put the Q80 write back before
the refusal branch, or the Q81 zero into the failure branch, and the case goes red.
"""
import os
import re
import subprocess
import sys

RENDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "render", "render")

# name, options pressed, env, expected states (one per press), footer must contain
# (one per press), and which two rows must match: ("before", n) or (n, m).
CASES = [
    ("a refused drive leaves the level row alone", "4", {"HB_FREE_PINS": "1"},
     ["REFUSED"], ["refused"], ("before", 0)),
    ("a failed read leaves the last good level in place", "5,5",
     {"HB_FREE_PINS": "1", "HB_GPIO_READ_SEQ": "1,fail"},
     ["READ", "FAILED"], ["reads", "Read failed"], (0, 1)),
    # The control, and the reason the two cases above mean anything: this one shows
    # the level row can move at all.
    ("control: a good read does set the level row", "5",
     {"HB_FREE_PINS": "1", "HB_GPIO_READ_LEVEL": "1"}, ["READ"], ["reads"], None),
]


def run(options, env):
    e = dict(os.environ)
    e.update(env)
    out = subprocess.run([RENDER, "appcall", "gpio", options],
                         capture_output=True, text=True, env=e)
    if out.returncode != 0:
        return None, out.stdout + out.stderr
    before = None
    afters = []
    for line in out.stdout.splitlines():
        if line.startswith("before|"):
            before = line
        elif line.startswith("after|"):
            afters.append(line)
    return (before, afters), out.stdout


def field(line, name):
    m = re.search(r"\|%s=([^|]*)" % re.escape(name), line or "")
    return m.group(1) if m else None


def main():
    failures = checks = 0
    for name, options, env, states, footers, same in CASES:
        got, raw = run(options, env)
        if not got or not got[0] or len(got[1]) != len(states):
            print("FAIL %s: the scene did not print one before and %d after lines\n%s"
                  % (name, len(states), raw))
            failures += 1
            continue
        before, afters = got
        for i, want in enumerate(states):
            checks += 1
            if field(afters[i], "state") != want:
                print("FAIL %s: press %d state is %r, want %r"
                      % (name, i + 1, field(afters[i], "state"), want))
                failures += 1
            checks += 1
            if footers[i].lower() not in (field(afters[i], "footer") or "").lower():
                print("FAIL %s: press %d footer is %r, want it to mention %r"
                      % (name, i + 1, field(afters[i], "footer"), footers[i]))
                failures += 1
        if same:
            a, b = same
            la = field(before, "Level") if a == "before" else field(afters[a], "Level")
            lb = field(afters[b], "Level")
            checks += 1
            if la != lb:
                print("FAIL %s: the level row moved from %r to %r on a path that must"
                      " not move it" % (name, la, lb))
                failures += 1
    # the control's own value: a run that never changes the row would make every
    # "unchanged" case above pass for the wrong reason.
    got, raw = run("5", {"HB_FREE_PINS": "1", "HB_GPIO_READ_LEVEL": "1"})
    checks += 1
    if not got or field(got[1][-1], "Level") != "1":
        print("FAIL the control did not reach level 1\n%s" % raw)
        failures += 1
    print("applayer: %d cases, %d checks, %d failed" % (len(CASES), checks, failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
