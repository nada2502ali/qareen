#!/usr/bin/env python3
"""The reader looking at the gates badge can see what the badge does not measure.

A green gates badge says the workflow passed. It does not say that three gates inside that run are quarantined - parked
on recorded conditions, neither passing nor blocking - and a surface that reports a state it did not measure is the
defect this repository has spent the day on. So the README carries one plain sentence under the badges, and this check
holds it to the runner's own table: the same gates, the same rows, the same date.

The same three must be in docs/GATES.md with their return conditions, because a quarantine that lives only in a dict is
a debt with no date, which is how a parked gate quietly stops being anyone's problem.

  python3 host/tests/check_readme_quarantine.py
"""
import importlib.util
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
RUNNER = ROOT / "host" / "tools" / "gates" / "run.py"
README = ROOT / "README.md"
GATES = ROOT / "docs" / "GATES.md"

NUMBER_WORDS = ["no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"]


def load_runner():
    spec = importlib.util.spec_from_file_location("hb_gate_runner", RUNNER)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    mod = load_runner()
    quarantine = dict(getattr(mod, "QUARANTINE", {}))
    since = dict(getattr(mod, "QUARANTINE_SINCE", {}))
    checks = 0
    failures = 0

    def ok(cond, sentence):
        nonlocal checks, failures
        checks += 1
        if not cond:
            failures += 1
            print("FAIL " + sentence)

    ok(bool(quarantine), "the runner has no quarantine table, so this check would pass on nothing")

    # The dates are part of the debt: a gate parked with no date is a gate parked for ever.
    for name in quarantine:
        ok(name in since, "gate %r is quarantined with no date recorded in QUARANTINE_SINCE" % name)

    readme = README.read_text()
    line = next((ln for ln in readme.splitlines() if "quarantined rather than passing" in ln), None)
    ok(line is not None, "README.md carries no sentence under the badges saying what the gates badge does not measure")
    if line is None:
        print("readme-quarantine: %d checks, %d failed" % (checks, failures))
        return 1

    for name in quarantine:
        ok(name in line, "the README sentence does not name the quarantined gate %r" % name)
    for name in since.values():
        ok(name in line, "the README sentence does not carry the date %r, so a reader cannot see how long it has been parked" % name)
    for row in sorted({re.match(r"Q\d+", msg).group(0) for msg in quarantine.values() if re.match(r"Q\d+", msg)}):
        ok(row in line, "the README sentence does not name row %s, so the condition has no pointer" % row)

    # The count word is the half that goes stale first when a gate is added or returns.
    words = re.findall(r"\b(no|one|two|three|four|five|six|seven|eight|nine|ten)\b", line.lower())
    want = NUMBER_WORDS[len(quarantine)] if len(quarantine) < len(NUMBER_WORDS) else str(len(quarantine))
    ok(want in words, "the README sentence does not say %r for %d quarantined gates; it reads %r"
       % (want, len(quarantine), line[:160]))

    # The sentence under the badges describes two badges in order, so the order is part of the claim: the first badge is
    # the one that moves on every push, and a reader who is told "the first badge is the gate set" must find it there.
    badges = re.findall(r"actions/workflows/([A-Za-z0-9_.-]+)/badge\.svg", readme)
    ok(len(badges) >= 2, "README.md carries %d badge(s); the sentence under them describes two" % len(badges))
    if len(badges) >= 2:
        ok(badges[0] == "gates.yml",
           "the first badge points at %r and the sentence calls the first badge the gate set" % badges[0])
        ok(badges[1] == "build.yml",
           "the second badge points at %r and the sentence calls the second badge the firmware build" % badges[1])
        for b in badges[:2]:
            ok((ROOT / ".github" / "workflows" / b).exists(),
               "README.md points a badge at %r and no such workflow exists" % b)

    # And the same three in the table a reader reaches when they want the conditions.
    gates = GATES.read_text()
    ok("## Quarantined gates" in gates, "docs/GATES.md has no section recording the quarantined gates")
    section = gates.split("## Quarantined gates", 1)[-1]
    # A row, not a mention: the gate's name appears in the section's prose as well, and a check that accepts a
    # substring passes on a table that no longer has the row. Each gate needs its own row, naming its row id.
    for name, msg in quarantine.items():
        row = re.search(r"^\| `%s` \| (Q\d+) \|" % re.escape(name), section, re.M)
        ok(row is not None, "docs/GATES.md has no quarantine row for %r (a mention in the prose is not a row)" % name)
        if row is not None:
            want_row = re.match(r"Q\d+", msg)
            ok(want_row is None or row.group(1) == want_row.group(0),
               "the row for %r names %s in docs/GATES.md and %s in the runner"
               % (name, row.group(1), want_row.group(0) if want_row else "no row"))
    for date in sorted(set(since.values())):
        ok(date in section, "docs/GATES.md does not record the date %r the quarantine was parked" % date)

    print("readme-quarantine: %d checks, %d failed" % (checks, failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
