#!/usr/bin/env python3
"""Run the gate set, and say what the set was.

The set was run by a script in /tmp that took its lines from two files cut when GATES held 50 and never
regenerated; by the time anyone looked GATES held 106, and the "50 of 50" that had been reported all day
was a count of the lines that ran rather than of the set (Q676). So the lines come from GATES itself,
through split_gates.py, which is the one owner of how the set is cut.

Three states, and the difference between them is the point:

  green   the gate exited 0
  FAILED  it exited non-zero and said why
  UNRUN   it was killed, or it declined to run (exit 2 from a checker that refuses an uncommitted tree)

A killed gate and a gate that was never run look the same from the outside, which is how an unlinked
suite and a two-minute control lived behind a green number. Neither is green here, and the unrun names
are printed at the end where a reader looks for the total.

    python3 host/tools/gates/run.py --half a
    python3 host/tools/gates/run.py --all --timeout 900
    python3 host/tools/gates/run.py --only srcset,callers
"""
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / "host" / "tests"))
import split_gates  # noqa: E402  the one owner of how the set is cut

RUN_CWD = ROOT / "host" / "render"
KILLED = (124, 137, -9, -15)


def last_line(text, limit=110):
    for line in reversed([l.strip() for l in text.splitlines() if l.strip()]):
        return line[:limit]
    return "(no output)"


def main():
    args = sys.argv[1:]
    half, only, timeout = None, None, 900
    if "--half" in args:
        half = args[args.index("--half") + 1]
    if "--only" in args:
        only = {n.strip() for n in args[args.index("--only") + 1].split(",") if n.strip()}
    if "--timeout" in args:
        timeout = int(args[args.index("--timeout") + 1])

    gates = split_gates.gates()
    if half in ("a", "b"):
        cut = (len(gates) + 1) // 2
        part = gates[:cut] if half == "a" else gates[cut:]
    elif only:
        part = [g for g in gates if g[0] in only]
        missing = only - {n for n, _ in part}
        if missing:
            sys.exit("run_gates: --only names gates that are not in GATES: %s" % ", ".join(sorted(missing)))
    else:
        part = gates
    if not part:
        sys.exit("run_gates: no gates selected - an empty set is not a pass")

    print("gates: %d of %d in the set, from '%s' to '%s'"
          % (len(part), len(gates), part[0][0], part[-1][0]))
    green, failed, unrun = [], [], []
    for name, cmd in part:
        try:
            r = subprocess.run(["sh", "-c", cmd], cwd=str(RUN_CWD), capture_output=True, text=True,
                               timeout=timeout)
            rc, out = r.returncode, (r.stdout or "") + (r.stderr or "")
        except subprocess.TimeoutExpired as e:
            rc = 124
            out = (e.stdout or b"").decode("utf-8", "replace") if isinstance(e.stdout, bytes) else (e.stdout or "")
        if rc == 0:
            green.append(name)
            print("gate %-22s green   %s" % (name, last_line(out)))
        elif rc in KILLED or (rc == 2 and "DIRTY" in out):
            unrun.append(name)
            print("gate %-22s UNRUN   %s" % (name, last_line(out)))
        else:
            failed.append(name)
            print("gate %-22s FAILED  %s" % (name, last_line(out)))

    print("gates: %d in the set; %d green, %d failed, %d UNRUN%s"
          % (len(part), len(green), len(failed), len(unrun),
             (": " + ", ".join(unrun)) if unrun else ""))
    if failed:
        return 1
    if unrun:
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
