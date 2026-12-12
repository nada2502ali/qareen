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

The facts come from the commit's own check-runs endpoint, never from a regex over the runs list - a pattern spanning
that JSON matches fields across two objects and produces a verdict out of two different runs, which is how a false
"completed success" was nearly reported by hand before this file existed.

Without a token there is nothing to read, and this exits 2 with NOT RUN in its own words rather than passing quietly:
a gate that cannot reach GitHub must not look green. It therefore shows as UNRUN in a local run, which is the honest
answer to "was the device build verified for this commit" on a box that cannot ask.

Usage: check_verdicts.py [--commits N] [--repo owner/name]
Env: GITHUB_TOKEN or GH_TOKEN, GITHUB_REPOSITORY.
"""
import json
import os
import sys
import urllib.error
import urllib.request

API = "https://api.github.com"
WANT_JOB = "device-build"
VERDICTS = ("success", "failure")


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
    repo = os.environ.get("GITHUB_REPOSITORY", "nada2502ali/qareen")
    commits = 20
    i = 1
    while i < len(argv):
        if argv[i] == "--commits" and i + 1 < len(argv):
            commits = int(argv[i + 1]); i += 2
        elif argv[i] == "--repo" and i + 1 < len(argv):
            repo = argv[i + 1]; i += 2
        else:
            i += 1

    token = os.environ.get("GITHUB_TOKEN") or os.environ.get("GH_TOKEN")
    if not token:
        return not_run("no GITHUB_TOKEN in this environment, so no commit's verdict was read - "
                       "this is not a pass, it is a check that could not run")

    try:
        shas = [c["sha"] for c in get("%s/repos/%s/commits?sha=main&per_page=%d" % (API, repo, commits), token)]
    except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
        return not_run("the GitHub API could not be read (%s), so no verdict was read" % e)

    missing = []
    for sha in shas:
        try:
            runs = get("%s/repos/%s/commits/%s/check-runs?per_page=100" % (API, repo, sha), token)
        except (urllib.error.URLError, urllib.error.HTTPError, OSError) as e:
            return not_run("the check-runs for %s could not be read (%s)" % (sha[:8], e))
        job = None
        for c in runs.get("check_runs", []):
            if c.get("name") == WANT_JOB:
                job = c
                break
        if job is None:
            missing.append((sha, "no %s job on the commit" % WANT_JOB))
        elif job.get("status") != "completed":
            missing.append((sha, "%s is %s, not concluded" % (WANT_JOB, job.get("status"))))
        elif job.get("conclusion") not in VERDICTS:
            missing.append((sha, "%s concluded %s, which is not a verdict" % (WANT_JOB, job.get("conclusion"))))

    if missing:
        print("check_verdicts: %d of the last %d commit(s) on %s have no device-build verdict:" %
              (len(missing), len(shas), repo))
        for sha, why in missing:
            print("  %s  %s" % (sha[:8], why))
        print("check_verdicts: a commit with no verdict is not a commit that passed - dispatch the gates workflow on "
              "that SHA, or fix why its run never concluded")
        return 1

    print("check_verdicts: %d of the last %d commit(s) on %s carry a %s verdict" %
          (len(shas), len(shas), repo, WANT_JOB))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
