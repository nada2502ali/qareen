#!/usr/bin/env python3
"""Q483 closed: the mission page's NOTE press records what the device observed, and claims nothing about conduct.

The press used to write "operator note: passive survey, no active testing performed" into the chain. The device
cannot know that: a person who transmitted could press it afterwards and the trail would say, with the standing of
a record the device wrote, that they did not. The record now carries the case, how many records the chain holds,
how many refusals the gate has answered, and which scope and operator the token names - and says plainly that it
makes no claim about conduct, and - the 2026-12-10 decision - it carries the scope id in force, the effects this
device has recorded, and the count of denied actions.

The effects count reads zero in the harness: there is no card there, so no outcome record is written, and a zero
that says so is the true number rather than a placeholder.

This reads the body the page handed to the writer, through the harness, and asserts on that body. The bytes on a
card are the writer's business and are covered by host/tests/test_evidence.c.
"""
import os
import re
import subprocess
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
RENDER = os.path.join(ROOT, "host/render/render")
BANNED = ["passive survey", "no active testing", "operator note:", "did not transmit", "no testing performed"]
WANTED = ["observed by this device", "case:", "records in the chain:", "gate refusals so far:",
          "effects recorded:", "conduct: not stated"]
problems = []


def main():
    if not os.path.exists(RENDER):
        sys.exit("check_mission_note: NOT RUN - %s is missing (build it first)" % RENDER)
    env = dict(os.environ)
    env["HB_ALLOW_DIRTY"] = "1"
    env["HB_BOARD"] = env.get("HB_BOARD", "t-embed-cc1101")
    out = subprocess.run([RENDER, "noteprobe"], env=env, capture_output=True, text=True, timeout=120)
    text = out.stdout + out.stderr
    if "note button: found" not in text:
        problems.append("the probe did not find the note button the page drew")
    bodies = re.findall(r"noteprobe\|body of (\S+):\n(.*?)(?=\nnoteprobe\||\Z)", text, re.S)
    if len(bodies) != 2:
        problems.append("expected two presses to produce two records, got %d" % len(bodies))
    for name, body in bodies:
        low = body.lower()
        for bad in BANNED:
            if bad in low:
                problems.append("%s carries a claim about conduct the device cannot know: '%s'" % (name, bad))
        for want in WANTED:
            if want not in body:
                problems.append("%s does not carry '%s'" % (name, want))
        if not re.search(r"^case: \S+", body, re.M):
            problems.append("%s does not name the case" % name)
        if not re.search(r"^records in the chain: \d+", body, re.M):
            problems.append("%s does not say how many records the chain holds" % name)
    if len(bodies) == 2:
        (n1, b1), (n2, b2) = bodies
        if n1 == n2:
            problems.append("both presses named the same record '%s': a second press must not overwrite the first" % n1)
        c1 = re.search(r"^records in the chain: (\d+)", b1, re.M)
        c2 = re.search(r"^records in the chain: (\d+)", b2, re.M)
        if c1 and c2 and int(c2.group(1)) <= int(c1.group(1)):
            problems.append("the second record does not show the chain having grown: %s then %s"
                            % (c1.group(1), c2.group(1)))
    if problems:
        print("check_mission_note: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_mission_note: %d records read back, none claims conduct, both name the case and the chain count"
          % len(bodies))
    return 0


if __name__ == "__main__":
    sys.exit(main())
