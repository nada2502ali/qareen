#!/usr/bin/env python3
"""A commit on main with no verdict is not a commit that passed.

The evening of 2026-12-12: five pushes, and four of them never got a gates run that finished. The workflow's own
concurrency setting was right - `cancel-in-progress` was already false on main - but GitHub drops a QUEUED run in the
same group when a newer one is queued, so each push replaced the run the one before it was waiting for. Nothing said
so. "No verdict" read as "fine" for hours, and `hb_netmgr.c` - device-only code that nothing local compiles - was
pushed three times into that silence.

What this asserts, per commit on main: a check run named `device-build` exists on the commit, it has concluded, and
its conclusion is a verdict (success or failure). That is deliberately not "a run exists": the commit that started
this had one check run on it, named `deploy`, which says nothing about whether the firmware compiles. A run that
exists and says nothing about the device is the silence this gate is for.

**Which commits that applies to (amended 2026-12-19).** It applied to every commit in the window, which asked a
question its evidence cannot answer: a commit that changes only docs, the register, the site or a board manifest
cannot break a device build, so requiring a verdict for it kept the gate red on commits that had nothing to verify -
and a red with no subject teaches a reader to skip the line. The rule is now the one it always meant: a commit that
changes something the device build compiles or reads - source, headers, sdkconfig fragments, partitions, CMake or the
workflow that runs the build - must carry a verdict. The classification is one function (`needs_run`) and it is
tested in both directions by `--selftest`, which plants a .c path and a .md path and asserts the answer flips.

Two things keep this from becoming a gate that silently excuses. It prints every commit it excused, by sha, with the
number, so an excused commit is visible in the output rather than absent from it; and a window in which nothing needs
a run is an error, not a pass, because a classification that excuses everything is a broken classification.

The facts come from the commit's own check-runs endpoint, never from a regex over the runs list - a pattern spanning
that JSON matches fields across two objects and produces a verdict out of two different runs, which is how a false
"completed success" was nearly reported by hand before this file existed.

**The commit this run is judging (amended 2026-12-26).** The gate read `device-build` on the commit the run was
judging and required it to have concluded, which is a race with a sibling job: device-build takes about four minutes and
the host job between sixteen and twenty-six, so the answer depended on which finished first. It was green on 10556621
and red on 9953b334 with the same tree shape, and its own words on the red one - "a commit with no verdict is not a
commit that passed" - were a verdict about a run that was still going. A gate that is always red on a fresh commit
teaches a reader to ignore the line and takes the honest reds with it. So for the commit named by `GITHUB_SHA` and no
other, a `device-build` that has not concluded is stated as what it is - this run is the verdict it is waiting for -
and is not counted as missing. Every other commit in the window still needs a concluded verdict, and a `device-build`
that concluded with something that is not a verdict is still missing on every commit, including this one.

**A dropped run, covered by evidence (amended 2026-12-26).** A push that lands while another run is queued can have its
own run dropped by the workflow's concurrency group, so a commit that changed device code ends with no run at all -
23daeeeb, the unsealed-record commit, is one: `check-runs` and `actions/runs` both answer zero for it. That is the
silence this gate exists for, so it stays red by default. But the question underneath is narrower than "did this commit
have a run": it is whether any device code reached main without being built. When a later commit in the same window
carries a concluded device-build verdict and the device paths are identical between the two - proved by a diff of those
paths, not by ancestry, because ancestry says nothing about a revert in between - then that verdict covers the dropped
commit, and the gate says so by name. A commit whose device changes are not in any later judged tree is still missing.

Without a token there is nothing to read, and this exits 2 with NOT RUN in its own words rather than passing quietly:
a gate that cannot reach GitHub must not look green. It therefore shows as UNRUN in a local run, which is the honest
answer to "was the device build verified for this commit" on a box that cannot ask.

Usage: check_verdicts.py [--commits N] [--repo owner/name] [--selftest]
Env: GITHUB_TOKEN or GH_TOKEN, GITHUB_REPOSITORY.
"""
import json
import os
import subprocess
import sys
import urllib.error
import urllib.request

API = "https://api.github.com"
WANT_JOB = "device-build"
VERDICTS = ("success", "failure")

# Paths the device build compiles or reads. Everything here is a reason a commit needs a verdict; everything not
# here is a reason it does not. Written as one function so there is one owner of the answer.
COMPILED_SUFFIXES = (".c", ".h", ".hpp", ".hxx", ".cpp", ".cc", ".cxx", ".s", ".S")
COMPILED_NAMES = ("CMakeLists.txt", "idf_component.yml")
COMPILED_PREFIXES = ("sdkconfig", ".github/workflows/")
COMPILED_SUFFIX_EXTRA = (".cmake",)


def needs_run(paths):
    """True when a commit touching these paths could change what a device build produces or reads."""
    for path in paths:
        name = path.rsplit("/", 1)[-1]
        if path.endswith(COMPILED_SUFFIXES) or path.endswith(COMPILED_SUFFIX_EXTRA):
            return True
        if name in COMPILED_NAMES or name.startswith("Kconfig"):
            return True
        # Every partition table, not the one whose name was in the list first: the 8 MB class is
        # partitions_8mb.csv, and a rule that named partitions.csv excused the commit that changed it.
        if name.startswith("partitions") and name.endswith(".csv"):
            return True
        if name.startswith(COMPILED_PREFIXES) or path.startswith(COMPILED_PREFIXES):
            return True
    return False


def selftest():
    """The classification, both ways. A gate that excuses is only honest if its excuse can be shown to flip."""
    cases = [
        (["components/qareen/src/net/hb_netmgr.c"], True, "a source file"),
        (["components/qareen/interfaces/hb_hal.h"], True, "a header"),
        (["sdkconfig.t-deck"], True, "a board's sdkconfig fragment"),
        (["partitions.csv"], True, "the partition table"),
        (["partitions_8mb.csv"], True, "a second partition table"),
        (["CMakeLists.txt"], True, "a build file"),
        ([".github/workflows/build.yml"], True, "the workflow that runs the build"),
        (["docs/DECISIONS.md"], False, "a decision record"),
        (["docs/AUDIT/REGISTER.md"], False, "the register"),
        (["site/boards.json"], False, "the site"),
        (["components/qareen/boards/manifests/t-deck.json"], False, "a board manifest"),
        (["README.md", "docs/GATES.md"], False, "two documents"),
        (["docs/DECISIONS.md", "components/qareen/src/ui/hb_ui.c"], True, "a document and a source file"),
    ]
    # The exception, both ways: the commit this run is judging may still be waiting for its own device-build, and no
    # other commit may be excused for that reason, and no commit may be excused once the job has concluded.
    run = "aa" * 20
    exceptions = [
        (run, "in_progress", run, True, "the commit this run is judging, job still running"),
        (run, "queued", run, True, "the commit this run is judging, job queued"),
        ("bb" * 20, "in_progress", run, False, "an older commit, job still running"),
        (run, "completed", run, False, "the commit this run is judging, job concluded"),
        (run, "in_progress", "", False, "no run is judging anything here"),
    ]
    coverage = [
        (True, [], False, "a later verdict and a compare that came back with no files: unknown does not cover"),
        (True, ["docs/DECISIONS.md"], True, "a later verdict, only a document changed"),
        (True, ["components/qareen/src/core/hb_evidence.c"], False, "a later verdict, a source changed in between"),
        (True, ["sdkconfig.t-deck"], False, "a later verdict, a board fragment changed in between"),
        (False, [], False, "no later verdict, whatever the paths say"),
    ]
    # Two verdicts on one commit: the newest concluded one is the reading, in both directions, and the case
    # names the run id so the line that reports it cannot be read as "whichever was found first".
    doubles = [
        ([{"name": WANT_JOB, "id": 1, "status": "completed", "conclusion": "failure", "started_at": "2026-12-27T14:00:00Z"},
          {"name": WANT_JOB, "id": 2, "status": "completed", "conclusion": "success", "started_at": "2026-12-27T15:00:00Z"}],
         True, 2, "an older failure and a newer success"),
        ([{"name": WANT_JOB, "id": 1, "status": "completed", "conclusion": "success", "started_at": "2026-12-27T14:00:00Z"},
          {"name": WANT_JOB, "id": 2, "status": "completed", "conclusion": "failure", "started_at": "2026-12-27T15:00:00Z"}],
         True, 2, "an older success and a newer failure (judged, and it failed)"),
        ([{"name": WANT_JOB, "id": 3, "status": "completed", "conclusion": "success", "started_at": "2026-12-27T14:00:00Z"},
          {"name": WANT_JOB, "id": 4, "status": "in_progress", "conclusion": None, "started_at": "2026-12-27T15:00:00Z"}],
         True, 3, "a success and a newer run still going"),
    ]
    bad = 0
    for runs, want, want_id, what in doubles:
        job, concluded = latest_device_build({"check_runs": runs})
        got = concluded is not None and concluded.get("conclusion") in VERDICTS
        got_id = (concluded or job or {}).get("id")
        ok = got == want and got_id == want_id
        print("  %-40s %-34s %s" % (what, "run %s" % want_id, "ok" if ok else "FAIL (run %s)" % got_id))
        bad += 0 if ok else 1
    for paths, want, what in cases:
        got = needs_run(paths)
        ok = got == want
        print("  %-40s %-34s %s" % (what, "needs a run" if want else "excused", "ok" if ok else "FAIL"))
        bad += 0 if ok else 1
    for sha, status, running, want, what in exceptions:
        got = awaiting_this_run(sha, status, running)
        ok = got == want
        print("  %-40s %-34s %s" % (what, "awaiting this run" if want else "still missing", "ok" if ok else "FAIL"))
        bad += 0 if ok else 1
    for has, paths, want, what in coverage:
        got = covered_by_later(has, paths)
        ok = got == want
        print("  %-40s %-34s %s" % (what, "covered" if want else "still missing", "ok" if ok else "FAIL"))
        bad += 0 if ok else 1
    print("check_verdicts selftest: %d case(s), %d failed"
          % (len(cases) + len(exceptions) + len(coverage) + len(doubles), bad))
    return 1 if bad else 0


def push_refuses(old, new):
    """Refuse a push that carries more than one device-changing commit (D155).

    The hook is the first line and the dispatcher is the net: a push creates one run, for its head, so every device
    commit under that head is judged by nothing until the dispatcher repairs it - which costs a red CI run on main
    every time. The classification is needs_run(), the same function the gate uses, so the hook cannot drift from it.
    """
    try:
        revs = subprocess.run(["git", "log", "--format=%H", "%s..%s" % (old, new)],
                              capture_output=True, text=True, check=True).stdout.split()
    except (OSError, subprocess.CalledProcessError) as e:
        print("pre-push: the range %s..%s could not be read (%s), so this push is not checked" % (old[:8], new[:8], e))
        return 0
    device = []
    for rev in revs:
        files = subprocess.run(["git", "show", "--name-only", "--format=", rev],
                               capture_output=True, text=True).stdout.split()
        if needs_run([f for f in files if f]):
            subject = subprocess.run(["git", "log", "-1", "--format=%h %s", rev],
                                     capture_output=True, text=True).stdout.strip()
            device.append(subject)
    if len(device) <= 1:
        return 0
    print("pre-push: this push carries %d device-changing commits, and a push creates one run - for its head." % len(device))
    print("pre-push: the others would be judged by nothing until the dispatcher repairs them, at the cost of a red CI")
    print("pre-push: run on main. D155: one push per device-changing commit. The commits it found:")
    for d in device:
        print("  " + d)
    print("pre-push: push them one at a time, in order, each after its own set: git push <remote> <sha>:refs/heads/main")
    return 1


def latest_device_build(runs):
    """The newest concluded device-build check-run on a commit, and the newest one at all when none concluded.

    A commit can carry more than one: the dispatcher creates a second run when the first was its own fault
    (2026-12-27, a tag name with a slash in it reached the version stamp), and the second run's verdict is the
    later reading of the same fact. Two verdicts standing at once is how a false one survives - so the newest
    concluded one wins, the one before it is not consulted, and the line that names the commit names the run
    id it read."""
    cands = [c for c in runs.get("check_runs", []) if c.get("name") == WANT_JOB]
    if not cands:
        return None, None
    def when(c):
        return c.get("started_at") or c.get("completed_at") or ""
    concluded = [c for c in cands if c.get("status") == "completed"]
    newest = sorted(concluded or cands, key=when, reverse=True)[0]
    return newest, (newest if concluded else None)


def covered_by_later(later_has_verdict, changed_paths):
    """True when a later commit's verdict covers an earlier one: the later commit has a verdict and nothing the device
    build compiles or reads differs between them.

    The paths are the compare API's file list between the two commits, so a change that was reverted in between shows up
    here and the coverage is refused - ancestry alone would have called the reverted commit covered.

    An EMPTY list is not "nothing changed": the compare API answers with no files for a status it cannot diff (identical,
    behind, or a body the reader did not get), and reading that as "no device paths" covered a dropped commit that
    certainly had device changes in it. On 2026-12-29 the gate called 7e7861c7 unjudged and the dispatcher, asking the
    same question minutes later, found nothing missing - the only way that answer exists is a compare that came back
    without its file list, because the diff between that commit and every later one contains
    components/qareen/interfaces/hb_hal_host.c, which needs_run() calls a device path. So an empty list is "unknown",
    and unknown does not cover."""
    return bool(later_has_verdict) and bool(changed_paths) and not needs_run(changed_paths)


def awaiting_this_run(sha, status, running):
    """True when this is the commit the current run is judging and its device-build has not concluded yet.

    The one exception, and it is narrow on purpose: only the commit this run is running on, only while the job is
    unfinished. A concluded job that is not a verdict is never excused, on any commit."""
    return bool(running) and sha == running and status != "completed"


def not_run(why):
    print("NOT RUN: check_verdicts: %s" % why)
    return 2


def get(url, token):
    req = urllib.request.Request(url, headers={
        "Authorization": "Bearer %s" % token,
        "Accept": "application/vnd.github+json",
        "X-GitHub-Api-Version": "2022-11-28",
        "User-Agent": "qareen-check-verdicts",
    })
    with urllib.request.urlopen(req, timeout=20) as r:
        return json.load(r)


def main(argv):
    if "--selftest" in argv:
        return selftest()
    repo = os.environ.get("GITHUB_REPOSITORY", "nada2502ali/qareen")
    commits = 20
    list_failed = False
    push_check = None
    i = 1
    while i < len(argv):
        if argv[i] == "--commits" and i + 1 < len(argv):
            commits = int(argv[i + 1]); i += 2
        elif argv[i] == "--push-check" and i + 2 < len(argv):
            # D155 made mechanical: a push may carry docs, register and manifest commits behind a device commit, but
            # not two device-changing commits, because the push creates one run and the rest are judged by nothing.
            push_check = (argv[i + 1], argv[i + 2]); i += 3
        elif argv[i] == "--list-failed":
            # Q12: the commits whose newest device-build concluded failure. A failure IS a verdict - the gate's
            # question is whether the commit was judged - but a commit judged by a run the dispatcher made on a
            # broken ref name is a commit judged by a mistake, and the dispatcher uses this list to offer it one
            # more run through its tag. It is not an excuse: a commit that fails its own run stays failed.
            list_failed = True; i += 1
        elif argv[i] == "--list-missing":
            # Removed 2026-12-29: this flag and the gate's failing run asked the same question and gave different
            # answers on the same push, so the dispatcher reads the failing run's own "missing <sha>" lines instead.
            # Kept as a refusal rather than silently ignored, because a caller still passing it would otherwise get a
            # verdict-shaped answer from a mode that no longer exists.
            sys.stderr.write("check_verdicts: --list-missing is gone - read the 'check_verdicts: missing <sha>' lines "
                             "from the failing run, which is the same list the gate fails on\n")
            return 2
        elif argv[i] == "--repo" and i + 1 < len(argv):
            repo = argv[i + 1]; i += 2
        else:
            i += 1

    if push_check is not None:
        return push_refuses(push_check[0], push_check[1])

    token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
    if not token:
        return not_run("no GITHUB_TOKEN in this environment, so no commit's verdict was read - "
                       "this is not a pass, it is a check that could not run")

    try:
        shas = [c["sha"] for c in get("%s/repos/%s/commits?sha=main&per_page=%d" % (API, repo, commits), token)]
    except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
        return not_run("the GitHub API could not be read (%s), so no verdict was read" % e)

    missing = []
    excused = []
    awaiting = []
    covered = []
    judged = {}          # sha -> True when it carries a concluded device-build verdict
    judged_by = {}       # sha -> the check-run id that verdict was read from
    failed = []          # shas whose newest concluded device-build concluded failure
    needed = 0
    running = os.environ.get("GITHUB_SHA", "")
    for sha in shas:
        try:
            detail = get("%s/repos/%s/commits/%s" % (API, repo, sha), token)
            paths = [f.get("filename", "") for f in detail.get("files", [])]
        except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
            return not_run("the files a commit touched could not be read for %s (%s)" % (sha[:8], e))
        if not needs_run(paths):
            excused.append(sha[:8])
            continue
        needed += 1
        try:
            runs = get("%s/repos/%s/commits/%s/check-runs?per_page=100" % (API, repo, sha), token)
        except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
            return not_run("the check-runs for %s could not be read (%s)" % (sha[:8], e))
        job, concluded = latest_device_build(runs)
        status = "absent" if job is None else job.get("status")
        has_verdict = job is not None and job.get("status") == "completed" and job.get("conclusion") in VERDICTS
        judged[sha] = has_verdict
        if job is not None:
            judged_by[sha] = job.get("id")
        if concluded is not None and concluded.get("conclusion") == "failure":
            failed.append(sha)
        if awaiting_this_run(sha, status, running):
            awaiting.append(sha[:8])
        elif job is None:
            missing.append((sha, "no %s job on the commit" % WANT_JOB))
        elif job.get("status") != "completed":
            missing.append((sha, "%s is %s, not concluded (read run %s)" % (WANT_JOB, job.get("status"), job.get("id"))))
        elif job.get("conclusion") not in VERDICTS:
            missing.append((sha, "%s concluded %s, which is not a verdict (read run %s)"
                            % (WANT_JOB, job.get("conclusion"), job.get("id"))))

    # A dropped run is covered when a later commit in this window has a verdict and the device paths are identical
    # between the two. Later means earlier in `shas`, which is newest first.
    def verdict_of(sha):
        """The verdict on one commit, read once and kept. Excused commits are not skipped here: a commit that changed
        nothing the device build compiles still has a device-build job, and its verdict is exactly what covers a dropped
        run earlier in the window."""
        if sha in judged:
            return judged[sha]
        try:
            runs = get("%s/repos/%s/commits/%s/check-runs?per_page=100" % (API, repo, sha), token)
        except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
            return None
        job, concluded = latest_device_build(runs)
        if job is not None and concluded is not None:
            judged_by[sha] = concluded.get("id")
            judged[sha] = concluded.get("conclusion") in VERDICTS
            return judged[sha]
        judged[sha] = False
        return False

    still_missing = []
    for sha, why in missing:
        later = shas[:shas.index(sha)]
        cover = None
        for cand in later:
            if not verdict_of(cand):
                continue
            try:
                diff = get("%s/repos/%s/compare/%s...%s" % (API, repo, sha, cand), token)
                changed = [f.get("filename", "") for f in diff.get("files", [])]
            except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
                return not_run("the diff between %s and %s could not be read (%s)" % (sha[:8], cand[:8], e))
            if covered_by_later(True, changed):
                cover = cand
                break
        if cover:
            covered.append((sha[:8], cover[:8]))
        else:
            still_missing.append((sha, why))
    missing = still_missing

    if needed == 0:
        print("check_verdicts: none of the last %d commit(s) on %s changes anything a device build compiles - "
              "the classification is wrong, not the product" % (len(shas), repo))
        return 1
    if list_failed:
        for sha in failed:
            print(sha)
        return 0
    if missing:
        print("check_verdicts: %d of the last %d commit(s) on %s change what a device build compiles and have no "
              "device-build verdict:" % (len(missing), len(shas), repo))
        for sha, why in missing:
            # One line per commit with the FULL sha, because the dispatcher reads this list rather than a second copy
            # of it: the flag path and the gate path asked the same question and gave different answers on 2026-12-29,
            # and the repair is that there is one answer, printed here, by the check that fails.
            print("check_verdicts: missing %s %s" % (sha, why))
            print("  %s  %s" % (sha[:8], why))
        print("check_verdicts: a commit with no verdict is not a commit that passed - dispatch the gates workflow on "
              "that SHA, or fix why its run never concluded")
        return 1

    for sha, job_id in sorted(judged_by.items()):
        if sha[:8] not in excused and sha not in [m[0] for m in missing]:
            print("check_verdicts: %s judged from run %s" % (sha[:8], job_id))
    for dropped, by in covered:
        print("check_verdicts: %s has no run of its own; %s carries a concluded %s verdict and the device paths are "
              "unchanged between them, so that verdict covers it - named, not excused silently" % (dropped, by, WANT_JOB))
    if awaiting:
        print("check_verdicts: %s is the commit this run is judging and its %s has not concluded yet, so this run is "
              "the verdict it is waiting for - stated, not counted as a pass" % (", ".join(awaiting), WANT_JOB))
    print("check_verdicts: %d of the last %d commit(s) on %s change what a device build compiles and carry a %s "
          "verdict; %d excused as docs, register, site or manifest%s" %
          (needed, len(shas), repo, WANT_JOB, len(excused),
           (": " + ", ".join(excused)) if excused else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
