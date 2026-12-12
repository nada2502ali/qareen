#!/usr/bin/env python3
"""Account for every CBMC harness in the tree, and for what each cbmc step claims.

Three defects this exists to stop, all found on 2026-12-07:

  * a harness nobody runs - gate_per_effect.c carries 12 assertions and was in no
    workflow step at all;
  * a harness that asserts nothing - table.c prints and would have reported
    "VERIFICATION SUCCESSFUL" for a file with no property in it;
  * a bound presented as a proof - every step used --unwind N without
    --unwinding-assertions, so a bound that was too small read exactly like a proof
    that holds.

Every .c under host/tests/cbmc is either a proof the workflow runs, or declared in
host/tests/cbmc/NOT-PROOFS with the reason it is not one. A proof the workflow runs
must contain an assertion, and every cbmc invocation must carry --unwinding-assertions.
"""
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
CBMC = HERE / "cbmc"
NOT_PROOFS = CBMC / "NOT-PROOFS"
WORKFLOW = HERE.parent.parent / ".github" / "workflows" / "gates.yml"


def declared():
    rows = {}
    if NOT_PROOFS.exists():
        for line in NOT_PROOFS.read_text().splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name, sep, why = line.partition("  ")
            if not sep or not why.strip():
                raise SystemExit("NOT-PROOFS: %r has no reason. A harness that is not a "
                                 "proof must say why, or it is a proof nobody runs." % line)
            rows[name.strip()] = why.strip()
    return rows


def cbmc_invocations(text):
    """The lines that actually run cbmc, not every line that mentions it.

    "cbmc " as a substring matched two lines that invoke nothing: the host job's own
    `bash .github/ci/step.sh host-cbmc "python3 host/tests/check_cbmc.py"`, where the word is part of a step name, and
    a YAML comment that says "... host and cbmc were red". Both were reported as cbmc steps with no
    --unwinding-assertions, so this check was red at every head and read past, because the step that runs it was
    skipped behind a failing gate set - a checker whose only findings are about itself is not checking anything.
    A step name carries the word between a hyphen and a space, and prose carries it in a comment; an invocation has it
    as a command of its own.
    """
    out = []
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith("#") or re.match(r"-?\s*name:", line):
            # a step's name is prose, and a step called "how cbmc works" runs nothing
            continue
        if " #" in line:
            line = line.split(" #", 1)[0]
        if re.search(r"(?<![-_\w])cbmc\s", line):
            out.append(line)
    return out


def main():
    problems = []
    # shell continuations join a command across lines; a checker that reads line by
    # line would miss half of every step it is checking.
    workflow = WORKFLOW.read_text().replace("\\\n", " ")
    steps = [l for l in cbmc_invocations(workflow) if "apt-get" not in l]
    run_names = set()
    for step in steps:
        if "--unwinding-assertions" not in step:
            problems.append("a cbmc step has no --unwinding-assertions, so a bound that is "
                            "too small reads like a proof: " + step.strip()[:90])
        for m in re.finditer(r"(?:host/tests/cbmc/|cbmc/)?([A-Za-z0-9_/]+\.c)", step):
            run_names.add(pathlib.Path(m.group(1)).name)

    # Q584 closed: the workflow used to carry a cbmc line per proof and now runs one command, run.sh, which derives
    # the bounds from the tables. This checker still looked for the lines, so it reported eight harnesses as "not run
    # by any cbmc step" while the job that runs them was green - a gate that is red at HEAD and read past is a gate
    # that has stopped meaning anything, and every other green in that job is worth less because of it. run.sh is the
    # run list now, and it is read with the same two requirements: a bound assertion on every proof, and no harness
    # outside the list unless NOT-PROOFS declares it.
    runner = CBMC / "run.sh"
    run_steps = []
    if runner.exists():
        for ln in runner.read_text().splitlines():
            if ln.lstrip().startswith("#") or " cbmc " not in " " + ln:
                continue
            run_steps.append(ln)
            if "--unwinding-assertions" not in ln:
                problems.append("a proof in run.sh has no --unwinding-assertions, so a bound that is too small "
                                "reads like a proof: " + ln.strip()[:90])
            for m in re.finditer(r"([A-Za-z0-9_/]+\.c)", ln):
                run_names.add(pathlib.Path(m.group(1)).name)
    else:
        problems.append("no host/tests/cbmc/run.sh - the proofs' run list is missing, and a checker with no run "
                        "list measures nothing")
    if not run_steps:
        problems.append("run.sh names no cbmc command - an empty run list is not a pass")

    skip = declared()
    for path in sorted(CBMC.rglob("*.c")):
        rel = path.relative_to(CBMC).as_posix()
        if path.name in skip:
            continue
        if path.name not in run_names:
            problems.append("%s is not run by any cbmc step and is not declared in "
                            "NOT-PROOFS: a proof nobody runs is a green nobody earned" % rel)
        text = path.read_text()
        if "__CPROVER_assert" not in text:
            problems.append("%s contains no __CPROVER_assert: cbmc would report SUCCESSFUL "
                            "for a file that asserts nothing" % rel)

    if problems:
        for p in problems:
            print("check_cbmc: " + p)
        return 1
    print("check_cbmc: %d harnesses, %d cbmc steps in the workflow and %d in run.sh, every step asserts its bound"
          % (len(list(CBMC.rglob("*.c"))), len(steps), len(run_steps)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
