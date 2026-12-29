#!/usr/bin/env python3
"""Dispatch a gates run on every device-changing commit that has no verdict of its own.

Why this exists. A run is created by a push, one per push, for the commit the push lands on. Push three
commits at once and the two under the head are never judged by anything, however the concurrency group is
set - and on 2026-12-27 that is exactly what happened: 37659333 changes app_mission.c, hb_apps_ui.c and
the render stubs, it went up in the same push as d788ce05, and it has no check-run at all. check_verdicts
named it (`a commit with no verdict is not a commit that passed - dispatch the gates workflow on that
SHA`), which is the gate doing its job; what was missing was anybody with a token to act on the sentence.

The runner has one. So this runs after the set and does one thing: read the commits check_verdicts names in its
own failing run (the `check_verdicts: missing <sha>` lines, so the rules and the list live in one place) and
dispatch gates on them.

Two conditions, both about not making it worse:

  bounded     at most MAX_PER_RUN dispatches per run, so a broken dispatcher cannot spin. The rest wait
              for the next push's run, which is the same list one commit later.
  idempotent  a sha that already has a run is skipped, whatever state that run is in - queued, running or
              concluded. Without this, two runs finishing at once would dispatch the same sha twice, and a
              dispatched run's own dispatch step would see its target still queued and dispatch it again.

The first tag this ever made was `verdict/37659333` and it was removed on 2026-12-27, by hand, with the
owner's word: the slash reached the version stamp, the device build stopped before it started, and the run
left a failed verdict on a commit whose only fault was the name of the ref it was judged from. A false fact
about the repository standing in the record is worse than the deletion, so the tag is gone, the run it made
stays on the sha, and the name is `verdict-<short sha>` from here on. The check that decides whether to
dispatch is per tag, not per sha, so a run on a ref we no longer use cannot block the commit from being
judged again.

A dispatched run has to be created with a branch or a tag as its ref, never a bare sha, so the commit that
needs judging gets a tag of its own - `verdict-<short sha>` - and the run is dispatched on that. The tag
points at the commit, so the run's head_sha is that commit and its device-build verdict attaches to it,
which is the whole point; and the tag is a record that this commit was judged and by what. It is pushed
with the workflow's own token (contents: write), so nothing here depends on a person remembering. Inside that run GITHUB_SHA is the target sha, so
awaiting_this_run() excuses it while its own device-build is still going, exactly as it does for a pushed
run.

Nothing here turns the set red: it prints what it dispatched and what it skipped, and exits 0. A gate that
fails because a repair could not be made is a gate that reports the repair, not the commit.
"""
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request

API = "https://api.github.com"
WORKFLOW = "gates.yml"
MAX_PER_RUN = 3
UA = "qareen-dispatch-missing"


def _req(url, token, data=None, method=None):
    headers = {
        "Authorization": "Bearer " + token,
        "Accept": "application/vnd.github+json",
        "X-GitHub-Api-Version": "2022-11-28",
        "User-Agent": UA,
    }
    body = None
    if data is not None:
        body = json.dumps(data).encode()
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(url, data=body, method=method, headers=headers)
    with urllib.request.urlopen(req, timeout=30) as r:
        raw = r.read()
        return json.loads(raw) if raw else {}


def say(level, msg):
    """Print a line the annotations endpoint can read without a token.

    A job that concludes success leaves its log behind a token, so an outcome only in stdout is an outcome
    nobody outside the runner can read - the same defect Q800 fixed for failures. A workflow command becomes
    an annotation, and the annotations endpoint answers unauthenticated on a public repository."""
    print(msg)
    print("::%s::%s" % (level, msg.replace("\n", " ")))


def _detail(e):
    try:
        return e.read().decode("utf-8", "replace")[:400]
    except Exception:
        return str(e)


MISSING = re.compile(r"^check_verdicts: missing ([0-9a-f]{40})\b")


def parse_missing(report):
    """The commits the gate's FAILING run named, in the order it named them.

    2026-12-29: this job used to ask the same gate a second question - `--list-missing` - and on one push the two
    answers disagreed: the gate failed on 7e7861c7 ("a commit with no verdict is not a commit that passed") while the
    dispatcher's list came back empty and it said "nothing to dispatch". A repair that reports success while the gate
    fails is worse than the red, because the next one of these looks handled. So the flag is gone and this reads the
    gate's own failure lines: one list, printed by the check that fails, and a divergence would have to be inside a
    single run rather than between two of them.
    """
    out = []
    for line in report.splitlines():
        m = MISSING.match(line.strip())
        if m and m.group(1) not in out:
            out.append(m.group(1))
    return out


def missing_commits(flag=None):
    """The commits check_verdicts names, from check_verdicts itself: its failing run for the missing list, and
    --list-failed for the commits that were judged and failed."""
    root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    gate = os.path.join(root, "host", "tests", "check_verdicts.py")
    argv = [sys.executable, gate] + ([flag] if flag else [])
    try:
        out = subprocess.run(argv, cwd=root, capture_output=True, text=True, timeout=180)
    except (OSError, subprocess.SubprocessError) as e:
        say("error", "dispatch_missing: check_verdicts could not be run (%s), so nothing was dispatched" % e)
        return None
    if flag:
        if out.returncode != 0:
            say("error", "dispatch_missing: check_verdicts %s exited %d, so nothing was dispatched"
                % (flag, out.returncode))
            for line in (out.stdout + out.stderr).strip().splitlines()[-6:]:
                print("  " + line)
            return None
        return [ln.strip() for ln in out.stdout.splitlines() if len(ln.strip()) == 40]
    # No flag: the gate exits 1 when it has something to say, and that is the answer, not an error.
    if out.returncode not in (0, 1):
        say("error", "dispatch_missing: check_verdicts exited %d, so nothing was dispatched" % out.returncode)
        for line in (out.stdout + out.stderr).strip().splitlines()[-6:]:
            print("  " + line)
        return None
    return parse_missing(out.stdout)


def selftest():
    """The divergence that made this a defect, as a case.

    2026-12-29: the gate named 7e7861c7 and the dispatcher's list came back empty on the same push. The two answers
    came from the same function asked at different moments, and the only way the second is empty is a cover pass that
    read a compare with no file list as "no device paths changed". Whatever the cause was that day, the property this
    file now has is that it cannot disagree with the gate: it reads the gate's failing lines. The case below is the
    shape of the disagreement - a commit the gate names - and asserts it reaches the dispatch list.
    """
    fails = 0
    named = "a" * 40
    report = ("check_verdicts: 1 of the last 20 commit(s) on o/r change what a device build compiles and have no "
              "device-build verdict:\n"
              "check_verdicts: missing %s hb_hal_host.c is a device path and nothing covers it\n"
              "  aaaaaaaa  hb_hal_host.c is a device path and nothing covers it\n"
              "check_verdicts: a commit with no verdict is not a commit that passed\n" % named)
    got = parse_missing(report)
    if got != [named]:
        fails += 1
        print("FAIL the gate named %s and the dispatcher read %r" % (named[:8], got))
    # A green run prints verdicts it read, and none of them is a missing commit.
    green = "check_verdicts: 1234abcd judged from run 99\ncheck_verdicts: 5678ef90 judged from run 100\n"
    if parse_missing(green):
        fails += 1
        print("FAIL a green report produced a missing commit: %r" % parse_missing(green))
    # The same sha twice is one dispatch, not two.
    if len(parse_missing(report + report)) != 1:
        fails += 1
        print("FAIL a report naming one commit twice produced two dispatches")
    print("dispatch_missing selftest: 3 case(s), %d failed" % fails)
    return 1 if fails else 0


def ensure_tag(sha):
    """A tag at the commit, pushed, so a run can be created on it. Returns (tag, why-not)."""
    tag = "verdict-" + sha[:8]
    have = subprocess.run(["git", "tag", "-l", tag], capture_output=True, text=True)
    if not have.stdout.strip():
        made = subprocess.run(["git", "tag", tag, sha], capture_output=True, text=True)
        if made.returncode != 0:
            return None, "the tag could not be made (%s)" % (made.stderr.strip() or made.returncode)
    pushed = subprocess.run(["git", "push", "origin", "refs/tags/" + tag], capture_output=True, text=True)
    if pushed.returncode != 0 and "already exists" not in (pushed.stderr or ""):
        return None, "the tag could not be pushed (%s)" % (pushed.stderr.strip().splitlines()[-1:] or pushed.returncode)
    return tag, ""


def main():
    token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
    repo = os.environ.get("GITHUB_REPOSITORY", "")
    if not token or not repo:
        say("error", "dispatch_missing: no token or no repository in the environment, so nothing was dispatched - "
            "this is not a pass, it is a repair that could not run")
        return 0
    if os.environ.get("GITHUB_EVENT_NAME") == "workflow_dispatch":
        # A dispatched run is the answer to a missing verdict, not a place to look for more: it would walk the
        # same list, find its own target still queued, and stop - but the rule is worth stating rather than
        # relying on the skip below to make it harmless.
        say("notice", "dispatch_missing: this run was dispatched, so it dispatches nothing - the next push's run "
            "picks up whatever is still unjudged")
        return 0

    shas = missing_commits()
    if shas is None:
        return 0
    # A commit whose newest device-build concluded failure HAS a verdict - the gate asks whether it was judged -
    # but it may be a failure of the ref it was judged from, which is our fault and not the commit's. It gets one
    # more offer, through its tag: the per-tag idempotence below means a commit that fails a run on that tag is
    # not offered again, so this cannot become a loop on a genuinely broken commit.
    failed = missing_commits("--list-failed") or []
    for sha in failed:
        if sha not in shas:
            shas.append(sha)
    if not shas:
        say("notice", "dispatch_missing: every device-changing commit in the window carries a verdict or is covered "
            "by a later one; nothing to dispatch")
        return 0

    dispatched, skipped, failed = [], [], []
    for sha in shas[:MAX_PER_RUN]:
        tag, why_not = ensure_tag(sha)
        if tag is None:
            failed.append((sha, why_not))
            continue
        try:
            runs = _req("%s/repos/%s/actions/workflows/%s/runs?head_sha=%s&per_page=20"
                        % (API, repo, WORKFLOW, sha), token)
        except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
            failed.append((sha, "its runs could not be read (%s)" % _detail(e)))
            continue
        # Idempotent per tag, not per sha. A run for this sha on ANOTHER ref is not this run: the first
        # dispatcher tagged verdict/37659333, the ref name reached the version stamp and the device build
        # failed on it ("QAREEN_VER is not a version string: 'verdict/37659333-3765933'"), so a tag with a
        # slash in it produces a failed verdict that is the dispatcher's fault and not the commit's. The
        # tag name is now verdict-<short sha>, and the check asks whether a run exists on THIS tag.
        seen_refs = [r.get("head_branch") or "" for r in runs.get("workflow_runs", [])]
        if tag in seen_refs:
            skipped.append((sha, "a run already exists for it on %s" % tag))
            continue
        try:
            _req("%s/repos/%s/actions/workflows/%s/dispatches" % (API, repo, WORKFLOW), token,
                 data={"ref": tag}, method="POST")
        except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
            failed.append((sha, "the dispatch was refused (%s)" % _detail(e)))
            continue
        dispatched.append((sha, tag))

    say("notice", "dispatch_missing: %d unjudged device-changing commit(s) in the window, at most %d dispatched "
        "per run" % (len(shas), MAX_PER_RUN))
    for sha, tag in dispatched:
        say("notice", "dispatch_missing: dispatched %s on %s" % (sha, tag))
    for sha, why in skipped:
        say("notice", "dispatch_missing: skipped %s  %s" % (sha, why))
    for sha, why in failed:
        say("error", "dispatch_missing: failed %s  %s" % (sha, why))
    if len(shas) > MAX_PER_RUN:
        say("notice", "dispatch_missing: %d left for the next run - this one is bounded on purpose"
            % (len(shas) - MAX_PER_RUN))
    return 0


if __name__ == "__main__":
    if "--selftest" in sys.argv[1:]:
        sys.exit(selftest())
    sys.exit(main())
