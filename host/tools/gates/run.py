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

--quiet-explain prints the one-line verdicts only. It exists so check_gate_explain.py can prove that what
this script prints about a failure cannot change what it decides about one.
"""
import json
import os
import pathlib
import re
import resource
import signal
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT / "host" / "tests"))
import split_gates  # noqa: E402  the one owner of how the set is cut

RUN_CWD = ROOT / "host" / "render"

# Where the fixtures are, stated rather than inherited. Four suites open "../tests/fixtures" and one opens
# "../../main/Kconfig.projbuild", so a suite that reads a fixture was passing or failing on the directory it was started
# in and on nothing else. Every suite already honours HB_FIXTURES as an override; the runner sets it, so the path is the
# same from any working directory (Q822).
FIXTURES = ROOT / "host" / "tests" / "fixtures"

# Q828: the frames a gate reads are the frames this run drew. Every gate is handed one directory, keyed by the tree, so a
# render from another commit cannot be found here and the sweep inside a gate writes where the gate reads. Before this the
# gates read /tmp/hb-render, whatever had last written it, and reported another run's frames against this tree.
def run_out_dir(here):
    d = pathlib.Path("/tmp/hb-render-%s" % here.replace("+", "-"))
    d.mkdir(parents=True, exist_ok=True)
    return d


def tree_id():
    """What the number belongs to.

    A record keyed to a gate name alone lets a result from one commit satisfy the count for another, and the
    closing line then reads as a statement about a tree it never measured - the same defect as a count taken
    over a different population, arriving through a new door. So the record carries the tree it was made on:
    the commit, or "no-git" for an archive, plus whether the working tree had changes.
    """
    try:
        head = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=str(ROOT),
                              capture_output=True, text=True, timeout=20).stdout.strip()
        dirty = subprocess.run(["git", "status", "--porcelain"], cwd=str(ROOT),
                               capture_output=True, text=True, timeout=20).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return "no-git"
    if not head:
        return "no-git"
    return head + ("+dirty" if dirty else "")
# Gates that are run and reported but do not block a merge, with the reason each one is in here and what would
# take it out. A permanent red in the blocking set teaches everyone to ignore red; a red that is hidden teaches
# them the same thing more slowly. So these still run, still print their own line, and are counted separately in
# the summary - a green number must not be able to absorb them.
QUARANTINE = {
    # Q726: the gate's own line says its subject cannot move ("with the reset off terminal reads '0'"). It comes
    # back when it reads a value that can move, proved by going red on a planted editing defect.
    "editing": "Q726 - its subject cannot move; returns when it can",
    # Q742: documentation drift, not firmware: rows that were closed are still cited as live. It is a pass over
    # the register, not a fix, and it was paused by the owner. It comes back when the pass is run.
    "citations": "Q742 - closed rows cited as live; returns after the citations pass",
    # Q747: the gate fails on the size of a debt (21 naked controls at a ceiling of 21, and not all of the registered
    # ones hold) rather than on the tree being wrong. The 44 that do have controls still hold, which is not nothing.
    # It returns to blocking when every registered item is controlled or reasoned - the gate's own condition, no
    # number invented here. The naked count prints on every run whether it is quarantined or not, so the debt is on
    # the same screen as the green number and cannot go quiet.
    "negative-controls-a": "Q747 - 21 naked controls at the ceiling; returns when every item is controlled or reasoned",
    "negative-controls-b": "Q747 - the same debt, same condition",
}

# The date each quarantine was parked, because a parked gate is a debt and a debt with no date is a home. All four
# entries were added on 2026-12-11 (ee025e84 for editing and citations, c143ce58 for the negative-controls pair), read
# from git rather than remembered. check_readme_quarantine.py holds the README sentence, the GATES.md table and these two dicts together, so a
# gate cannot be parked here and stay invisible to the reader looking at the badge.
QUARANTINE_SINCE = {
    "editing": "2026-12-11",
    "citations": "2026-12-11",
    "negative-controls-a": "2026-12-11",
    "negative-controls-b": "2026-12-11",
}
KILLED = (124, 137, -9, -15)

# Q716: the set printed nothing at all when it was killed at 110 seconds, and the reason was not that it had
# nothing to say - it prints a line per gate as it goes. Piped to a file or a tail, Python's stdout is block
# buffered, so everything it had printed was still in a buffer when SIGTERM arrived. A run that is cut short
# has to leave the reading it already made: line buffering so every line is out as it happens, and a handler
# that prints the summary and names the gates it did not reach before it goes.
_CURRENT = {"proc": None, "part": [], "done": {}}


def _cut_short(signum, frame):  # noqa: ARG001
    # Q818: a signal can arrive while this process is inside a print - and with a failing gate's explanation the
    # prints got long enough that it did - and then the handler's own print re-enters the buffered writer and dies
    # with "reentrant call inside <_io.BufferedWriter>", losing the summary it exists to print. The summary is built
    # as a string and written with os.write, which does not re-enter the buffer.
    try:
        _cut_short_inner(signum, frame)
    except Exception as e:  # a handler that raises loses the reading it was called to print
        try:
            os.write(2, ("gates: the summary could not be printed (%s); the partial reading above stands\n" % e).encode())
        except OSError:
            pass
    raise SystemExit(0)


# Set once from main(). The signal handler reads it, and a handler cannot see main()'s locals: it raised
# NameError('explain_on') and the summary was lost exactly when it was needed - on the run that was cut short (Q676's
# second half: a summary that only prints on a clean finish reports nothing about the runs that went wrong).
explain_on = True


def _cut_short_inner(signum, frame):  # noqa: ARG001
    proc = _CURRENT.get("proc")
    if proc is not None and proc.poll() is None:
        try:
            proc.terminate()
        except OSError:
            pass
    part, done = _CURRENT.get("part") or [], _CURRENT.get("done") or {}
    # Every failure, by name, with its own output - printed after the summary so a red is readable without the resume
    # file, and in the same order for the same tree, whatever order the failures came in (Q823).
    for n, _ in part:
        c = done.get(n)
        if c and c["state"] == "FAILED" and not explain_on:
            print("\nfailed gate %s (exit %s): %s" % (n, c.get("rc"), c.get("cmd")), flush=True)
            print(c.get("out", "").rstrip(), flush=True)

    counted = [done[n] for n, _ in part if n in done]
    g = [c["name"] for c in counted if c["state"] == "green"]
    f_ = [c["name"] for c in counted if c["state"] == "FAILED"]
    u = [c["name"] for c in counted if c["state"] == "UNRUN"]
    q = [c["name"] for c in counted if c["state"] == "QUARANTINED"]
    notrun = [n for n, _ in part if n not in done]
    print("FAILED: gates: the run was stopped by signal %d before it finished. It read %d of %d: %d green, %d failed, "
          "%d UNRUN, %d not reached%s%s - a partial reading that names itself, not a silence"
          % (signum, len(counted), len(part), len(g), len(f_), len(u), len(notrun),
             ((" - failed: " + ", ".join(f_)) if f_ else ""),
             ((" - not reached: " + ", ".join(notrun)) if notrun else "")), flush=True)
    raise SystemExit(2)


def unrun_str(counted, names):
    """The UNRUN list with the evidence that tells a kill from a refusal to run.

    Written once because it was written twice: the partial-run line carried each gate's exit code and peak memory and
    the resume line - the one CI always takes, since the workflow passes --resume - printed the names alone. So the
    instrumentation added for the negative-controls halves was proved on a branch the CI does not take, and the run at
    214c929d read "UNRUN: negative-controls-a, negative-controls-b" with no exit code and no peak, which is exactly the
    reading it existed to provide. 137 is a kill, 124 a timeout, 2 with DIRTY a checker refusing an uncommitted tree.
    """
    out = []
    for n in names:
        c = next((c for c in counted if c["name"] == n), None)
        rc = c["rc"] if c else "?"
        peak = c.get("peak_kb") if c else None
        out.append("%s (exit %s%s)" % (n, rc, ", peak %d MB" % (peak // 1024) if peak else ""))
    return ", ".join(out)


def last_line(text, limit=110):
    for line in reversed([l.strip() for l in text.splitlines() if l.strip()]):
        return line[:limit]
    return "(no output)"


def explain(name, cmd, rc, out, limit_ctx=30, limit_tail=40):
    """A failing gate's own words, in the order that reads: the reason, then the end, then what ran.

    The line above this is one line - the gate's last - and it was all a CI annotation ever carried, so a
    failing suite inside a nested make printed "make[1]: *** [Makefile:289: suites] Error 2" and the
    compiler's message never reached a reader (Q806). Same defect as the CI annotations one layer down:
    the channel showed the verdict and dropped the reason.

    Three parts, and each says what it left out:
      1. the lines around the FIRST failure marker, because the reason comes before the verdict;
      2. the last lines, because the end of the story is where a tool usually says what it gave up on;
      3. the command and its exit code, because a reader has to be able to run it again.
    """
    lines = [l for l in out.splitlines()]
    total = len(lines)
    marker = None
    for i, l in enumerate(lines):
        if re.search(r"(error:|Error [0-9]|FAILED|FAIL |failed:|undefined reference|cannot find|out of memory|Killed|Traceback)", l):
            marker = i + 1
            break
    print("      %s failed (exit %s); its own words:" % (name, rc), flush=True)
    if marker:
        a = max(1, marker - limit_ctx)
        b = min(total, marker + 40)  # Q820: five lines after the marker ended before a suite said what it saw
        print("      lines %d-%d of %d, around the first failure marker at line %d (%d after it not shown):"
              % (a, b, total, marker, total - b), flush=True)
        for l in lines[a - 1:b]:
            print("        %s" % l, flush=True)
    if total > limit_tail:
        print("      last %d of %d lines (%d dropped):" % (limit_tail, total, total - limit_tail), flush=True)
    else:
        print("      all %d lines:" % total, flush=True)
    for l in lines[-limit_tail:]:
        print("        %s" % l, flush=True)
    print("      command: %s" % cmd, flush=True)
    print("      exit: %s" % rc, flush=True)


def sweep_dir(here):
    """The one sweep directory for a tree (Q879, closed at e861c860). Keyed by the tree, not the clock, so a re-run reads what the last run
    measured instead of measuring again - which is what makes the resume file honest. Read-only for every reader."""
    return pathlib.Path("/tmp/hb-sweep-%s" % here.replace("+", "-"))


def unsilence(cmd):
    """The gate's command with its redirections to /dev/null replaced by 2>&1.

    A gate writes "make -s sweep >/dev/null 2>&1 && check" to keep a passing run quiet, and the same line throws away
    the only reason a failing run has. Replacing the redirect rather than editing twenty Makefile lines means a gate
    added tomorrow gets the reading without knowing this exists (Q878, closed at 9c48c57d).
    """
    return cmd.replace(">/dev/null 2>&1", "2>&1").replace(">/dev/null", "2>&1")


def main():
    sys.stdout.reconfigure(line_buffering=True)
    for sig in (signal.SIGTERM, signal.SIGINT):
        signal.signal(sig, _cut_short)
    args = sys.argv[1:]
    half, only, timeout, resume = None, None, 900, None
    global explain_on
    explain_on = "--quiet-explain" not in args
    if "--quiet-explain" in args:
        args = [a for a in args if a != "--quiet-explain"]
    if "--half" in args:
        half = args[args.index("--half") + 1]
    skip = set()
    if "--skip" in args:
        skip = {n.strip() for n in args[args.index("--skip") + 1].split(",") if n.strip()}
    if "--only" in args:
        only = {n.strip() for n in args[args.index("--only") + 1].split(",") if n.strip()}
    if "--timeout" in args:
        timeout = int(args[args.index("--timeout") + 1])
    if "--resume" in args:
        # A set that cannot be finished inside one command window is finished across several, and the record
        # of what already ran lives in a file rather than in somebody's memory of which gates they had reached.
        # Each line is one gate's result, appended as it happens, so a run that is killed leaves the gates it
        # did finish and the next call picks up from there. Without this, a long set is either not run or run
        # again from the top, and both of those end with a number nobody can defend.
        resume = pathlib.Path(args[args.index("--resume") + 1])

    gates = split_gates.gates()
    # Q815: check_gate_explain needs a gate that fails, to compare what the runner decides with what it prints, and
    # for a while device-compile was the only one that failed in this tree - so when it was fixed the selftest went
    # red for having nothing to compare, which is the right refusal and the wrong dependency. With this variable set
    # the set carries one gate that fails on purpose, and the comparison no longer depends on the tree having a red.
    if os.environ.get("QAREEN_GATES_SELFTEST"):
        gates = gates + [("selftest-fail", "sh -c 'echo selftest: this gate fails on purpose; exit 1'")]
    if half in ("a", "b"):
        cut = (len(gates) + 1) // 2
        part = gates[:cut] if half == "a" else gates[cut:]
    elif only:
        part = [g for g in gates if g[0] in only]
        missing = only - {n for n, _ in part}
        if missing:
            sys.exit("run_gates: --only names gates that are not in GATES: %s" % ", ".join(sorted(missing)))
    else:
        part = [g for g in gates if g[0] not in skip]
    if not part:
        sys.exit("run_gates: no gates selected - an empty set is not a pass")

    print("gates: %d of %d in the set, from '%s' to '%s'"
          % (len(part), len(gates), part[0][0], part[-1][0]))
    here = tree_id()
    done = {}
    if resume is not None:
        keep = []
        if resume.exists():
            for line in resume.read_text().splitlines():
                if not line.strip():
                    continue
                rec = json.loads(line)
                if rec.get("tree") != here:
                    continue
                keep.append(line)
                done[rec["name"]] = rec
            stale = len(resume.read_text().splitlines()) - len(keep)
            if stale:
                print("gates: %d recorded result(s) discarded - they were measured on a different tree than %s, "
                      "and a result from one tree cannot stand in the count for another" % (stale, here))
        # Records for gates outside this selection are carried over, not dropped. The file is the record of what
        # already ran, and rewriting it empty meant a second call with --only lost the first call's gates: the
        # docstring promises a set finished across several commands, and the closing line then covered only the
        # gates of the last call (Q688).
        # MERGE, never replace. This rewrite used to keep only the records for gates outside the current selection, so
        # a --all run wrote the file empty at its own start: every record it then made was the only record in it, and a
        # run killed part-way left the file holding whatever it had reached and nothing of the gates it had read from
        # the file at the start (Q824). The file is the record of what ran; a run that cannot add to it must not
        # quietly start from less. Records read here are written back unchanged, and a gate that runs again appends a
        # later record for the same name, which supersedes the earlier one because the reader takes the last.
        carried = keep
        resume.write_text("".join(l + "\n" for l in carried))
        if carried:
            # How much of the set this run already holds, by number, so a reading that starts from a short file says so
            # instead of printing a line that looks whole (Q824).
            print("gates: %d earlier result(s) carried over in %s (%d of %d in the set already read)"
                  % (len(carried), resume, len({json.loads(l)["name"] for l in carried} & {n for n, _ in part}),
                     len(part)))
        print("gates: recording against tree %s in %s" % (here, resume))
    # Q879, closed at e861c860: the sweep is a gate and the readers read its directory, so it runs before them whatever order the Makefile
    # declares - a reader first on a cold tree would say NOT RUN about a sweep that was about to happen.
    part = sorted(part, key=lambda nc: (nc[0] != "sweep",))
    green, failed, unrun = [], [], []
    # Q878, closed at 9c48c57d: a gate that silences its child and then fails leaves a verdict with no reading beside it, and the reading
    # is the only thing that says what to fix. Twice in one day a nine-gate group looked like nine defects when it was
    # one cause, and both times the cause was in a child whose output the gate had thrown away. The runner keeps it
    # instead of asking twenty gate lines to stop redirecting: every ">/dev/null" in a gate's command is replaced by
    # "2>&1" before the child runs, so the child's own words reach the failure line and the explain block.

    _CURRENT["part"], _CURRENT["done"] = part, done
    for name, cmd in part:
        # Only a green earns the skip. A recorded failure is re-run every time: a red that cannot be cleared by fixing
        # its cause turns the file into a place failures go to die, which is the same defect as a green that means
        # nothing. The skip exists to make the resume cheap, and cheap is the wrong trade for a red.
        if name in done and done[name]["state"] == "green":
            continue
        if name in done:
            print("gate %-22s re-run: its last record is %s, and only a green is skipped"
                  % (name, done[name]["state"]), flush=True)
        try:
            proc = subprocess.Popen(["sh", "-c", unsilence(cmd)], cwd=str(RUN_CWD), stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True,
                                    env=dict(os.environ, HB_FIXTURES=str(FIXTURES), HB_REPO_ROOT=str(ROOT),
                                             HB_OUT_DIR=str(run_out_dir(here)),
                                             HB_SWEEP_DIR=str(sweep_dir(here))))
            _CURRENT["proc"] = proc
            # Peak memory of the child and everything it spawned, as a high-water mark. A gate that is killed has no
            # exit code of its own that says why, so the number that separates "ran out of memory" from "was killed for
            # time" has to be recorded at the only moment it exists. ru_maxrss is a high-water mark over all children,
            # so it is reported only when this gate set a new one.
            mem_before = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
            try:
                o, _ = proc.communicate(timeout=timeout)
            except subprocess.TimeoutExpired:
                proc.kill()
                o, _ = proc.communicate()
                rc = 124
                out = o or ""
            else:
                rc, out = proc.returncode, (o or "")
        except OSError as e:
            rc, out = 126, str(e)
        finally:
            _CURRENT["proc"] = None
        mem_after = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
        peak_kb = mem_after if mem_after > mem_before else None
        # UNRUN is for a capability THIS MACHINE DOES NOT HAVE. FAILED is for a capability THIS RUN WAS SUPPOSED TO
        # HAVE. That is the whole rule, and it is written here because the next person will otherwise make UNRUN the
        # easy way out of a red.
        #
        # A checker that declines to run and says NOT RUN is the first kind: a token, a build, a network that this box
        # does not carry. A developer on a plane has made no claim about CI, so a local run does not fail for it - it
        # says UNRUN beside the gate and passes. In CI the same message is FAILED, because the token exists there by
        # construction and its absence is a broken workflow, not a missing capability: a gate that cannot check the one
        # thing it exists to check must never be the quiet one.
        #
        # DIRTY is neither: the tree could not be measured because it has uncommitted work, which is a state of this
        # checkout and not a missing capability, so it keeps failing the run wherever it happens.
        dirty = rc == 2 and "DIRTY" in out
        capability = rc == 2 and "NOT RUN" in out
        declines = rc == 2 and (dirty or capability)
        state = "green" if rc == 0 else ("UNRUN" if rc in KILLED or declines else "FAILED")
        if capability and os.environ.get("GITHUB_ACTIONS"):
            state = "FAILED"
        if state == "FAILED" and name in QUARANTINE:
            state = "QUARANTINED"
        # The gate's own output is kept, not only its last line. A record that keeps the last line turns a failure into
        # a name and a sentence, and the sentence is usually the summary the gate prints after the reason (Q823).
        done[name] = {"name": name, "state": state, "capability": capability, "peak_kb": peak_kb,
                      "last": last_line(out), "tree": here,
                      "rc": rc, "cmd": cmd, "out": out[-6000:]}
        m = re.search(r"(\d+) registered, (\d+) without a control", out)
        if m:
            done[name]["naked"] = "%s of %s without a control" % (m.group(2), m.group(1))
        if resume is not None:
            with resume.open("a") as f:
                f.write(json.dumps(done[name]) + "\n")
        print("gate %-22s %-7s %s" % (name, state, last_line(out)), flush=True)
        if state == "FAILED" and explain_on:
            explain(name, cmd, rc, out)

    counted = [done[n] for n, _ in part if n in done]
    g = [c["name"] for c in counted if c["state"] == "green"]
    f_ = [c["name"] for c in counted if c["state"] == "FAILED"]
    u = [c["name"] for c in counted if c["state"] == "UNRUN"]
    q = [c["name"] for c in counted if c["state"] == "QUARANTINED"]
    notrun = [n for n, _ in part if n not in done]
    # The read count is in the summary line itself, not only in the partial-run message: a green claim has to state how
    # many gates were actually read, because "gates green" gets quoted and "44 of 110" does not.
    # The label is what an annotation can see. A line that only says "gates:" is invisible from outside the runner, and
    # the annotation is the only reading available without admin rights - so a set that did not finish says FAILED, and
    # a set that read everything says gates. Without this, "the set ran out of time" and "a gate failed" looked the same
    # from outside for four rounds (Q742's neighbour, the host job).
    hard_unrun = [c["name"] for c in counted if c["state"] == "UNRUN" and not c.get("capability")]
    finished = not notrun and not hard_unrun and not f_
    print("%s %d in the set, at tree %s; READ %d of %d; %d green, %d failed, %d quarantined, %d UNRUN, "
          "%d not reached%s"
          % ("gates:" if finished else "FAILED: gates:", len(part), here, len(g) + len(f_) + len(u) + len(q),
             len(part), len(g), len(f_), len(q), len(u), len(notrun),
             ((" - failed: " + ", ".join(f_)) if f_ else "")
             + ((" - quarantined: " + ", ".join("%s (%s)" % (n, QUARANTINE[n]) for n in q)) if q else "")
             + ((" - UNRUN: " + unrun_str(counted, u)) if u else "")
             + ((" - not reached: " + ", ".join(notrun)) if notrun else "")))
    if resume is not None:
        # The set is the whole set, not the part this call happened to take. A run finished across several commands
        # has one closing line, and it states how much of the whole it read - because "55 of 55" was true of a half
        # and was read as true of the set. The exit code follows the whole set for the same reason.
        names = [n for n, _ in gates]
        whole = [done[n] for n in names if n in done]
        wg = [c["name"] for c in whole if c["state"] == "green"]
        wf = [c["name"] for c in whole if c["state"] == "FAILED"]
        wu = [c["name"] for c in whole if c["state"] == "UNRUN"]
        wu_hard = [c["name"] for c in whole if c["state"] == "UNRUN" and not c.get("capability")]
        # An UNRUN gate carries its exit code into the summary. "killed" and "declined" were one word for two different
        # things: 137 is a kill (the CI negative-controls halves die this way), 2 with DIRTY is a checker refusing an
        # uncommitted tree. A reader who cannot tell them apart spends a round decoding a red instead of acting on it.
        wq = [c["name"] for c in whole if c["state"] == "QUARANTINED"]
        # "not reached" is the phrase that tells a reader the reading is incomplete, so it belongs to a run that stopped
        # early and not to a gate this job never runs on purpose. device-compile and device-build are excluded in
        # GATES_RUN because they belong to the job that holds the ESP-IDF image; the run at 214c929d listed them beside
        # a truncated set's absences, which is one word for two facts - the same defect as "killed" and "declined"
        # sharing UNRUN before it was split.
        wskip = [n for n in names if n in skip and n not in done]
        wnot = [n for n in names if n not in done and n not in skip]
        print("gates: THE WHOLE SET, at tree %s; READ %d of %d; %d green, %d failed, %d quarantined, %d UNRUN, "
              "%d not reached%s"
              % (here, len(wg) + len(wf) + len(wu) + len(wq), len(names), len(wg), len(wf), len(wq), len(wu),
                 len(wnot),
                 ((" - failed: " + ", ".join(wf)) if wf else "")
                 + ((" - quarantined: " + ", ".join("%s (%s)" % (n, QUARANTINE[n]) for n in wq)) if wq else "")
                 + ((" - UNRUN: " + unrun_str(whole, wu)) if wu else "")
                 + ((" - not reached: " + ", ".join(wnot)) if wnot else "")
                 + ((" - not this job: " + ", ".join(wskip)) if wskip else "")))
        wnaked = [c["naked"] for c in whole if c.get("naked")]
        if wnaked:
            print("gates: the control debt, counted on every run whether or not it blocks: %s (Q747)"
                  % "; ".join(sorted(set(wnaked))))
        if wf:
            return 1
        if wu_hard or wnot:
            return 2
        return 0
    naked = [c["naked"] for c in counted if c.get("naked")]
    if naked:
        print("gates: the control debt, counted on every run whether or not it blocks: %s (Q747)"
              % "; ".join(sorted(set(naked))))
    if f_:
        return 1
    if hard_unrun or notrun:
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
