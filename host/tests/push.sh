#!/bin/bash
# Push, with the one gate that compiles for the chip already passed.
#
# A git hook cannot be relied on: an environment that sets core.hooksPath to /dev/null makes .githooks/pre-push
# inert, and this one did, so a push went out ungated while the hook looked installed. This script is the way
# that works everywhere - it runs device-build, refuses on a red, and only then pushes. The hook stays for
# clones that honour it; both call the same gate.
#
#   bash host/tests/push.sh
#
# Nothing here decides what a green means beyond what docs/GATES.md says: exit 0 and no line containing
# "error:" from idf.py build. It does not run the binary - there is no board.
set -u
root=$(cd "$(dirname "$0")/../.." && pwd)
# The gate set first. It is not fast - 153 gates, a 635-frame sweep and 101 suites, about fifteen minutes on the box
# that builds the frames (measured 2027-01-02) - and the sentence here called it four seconds for as long as that had
# stopped being true. It is still the set that catches everything the host can see, which is why it runs.
# The list is read out of the Makefile's GATES block rather than restated here: a second list is the defect the
# suite runner was rewritten to remove, and a gate added there has to be in this set by construction.
fast=$(cd "$root/host/render" && python3 - <<'PYFAST'
import re
s = open("Makefile", encoding="utf-8").read()
block = s.split("GATES :=", 1)[1].split("\n\n", 1)[0]
items = re.findall(r'(\S+)="([^"]*)"', block)
print(" ".join('%s="%s"' % (k, v) for k, v in items if k not in ("protected", "device-build", "negative-controls-a", "negative-controls-b")))
PYFAST
)
# The code graph is built by Joern, which is not on every box, so its age is reported rather than enforced: a gate
# that refuses a push until someone installs a toolchain is a wall nobody here can take down. The map todo promises
# "current whenever regenerated, and its age always stated", and this is the stated half.
sh "$root/host/tools/graph/age.sh" || true
# An empty derivation is a refused push, not a green one: if the GATES block ever stops looking the way this reads it,
# the fast set becomes nothing and every gate passes because none ran. The runner refuses an empty set too; this is the
# second lock on the same door, because this is the door a push walks through.
if [ -z "${fast// /}" ]; then
    echo "push: refused - no fast gates were derived from the Makefile's GATES block, so nothing was checked."
    exit 1
fi
# The suites run with the gates, not instead of them: the runner counts an empty suite list as a failure, and it
# is right to - a run that proved nothing is not a pass.
# Q515: the suites that declare a dependency are provisioned before they run. A skip now fails the run, so this is what
# keeps an ordinary push green without teaching anyone to ignore a skip - and a dependency that cannot be built refuses
# the push here, by name, instead of turning nineteen suites into passes that ran nothing.
if ! make -s -C "$root/host/tests" mbedcrypto >/tmp/push-mbedcrypto.log 2>&1; then
  echo "push: refused - the mbedcrypto archive the suites declare could not be built; see /tmp/push-mbedcrypto.log"
  exit 1
fi
# Q515, the same door as mbedcrypto and one suite further on: the widget-state suite declares libs: lvgl, a missing
# archive is a skip, and a skip fails the run. So the archive is provisioned here, and an archive that cannot be built
# refuses the push by name instead of turning that suite into a pass that ran nothing.
if ! make -s -C "$root/host/render" lvgl-archive >/tmp/push-lvgl.log 2>&1; then
  echo "push: refused - the lvgl archive the widget-state suite declares could not be built; see /tmp/push-lvgl.log"
  exit 1
fi
if ! make -s -C "$root/host/render" tests GATES="$fast"; then
    echo "push: refused - the fast gate set is red. A push gate that lets a red set out is a build check with a"
    echo "push: misleading name; fix the set and push again."
    exit 1
fi
QAREEN_ROOT="$root" bash "$root/host/tests/device_build.sh"
if [ $? -ne 0 ]; then
    echo "push: refused - device-build did not pass, so this tree has not been compiled for the chip."
    exit 1
fi
# The image the build just produced, measured before the push. image-fit is in the set above and reads UNRUN there by
# construction: the device build has to run last among the gates, because it rewrites the header every frame is stamped
# from, so the set cannot measure an image the tree has not built yet. CI measures it in the job that holds the image
# (Q825); this is the same measurement on the door, which is where a tree that no longer fits the smallest board would
# otherwise leave. The gate names the board, the image size and the partition size in one sentence, and a refusal here
# is the same refusal: the push does not go.
if ! ( cd "$root" && python3 host/tests/check_image_fit.py ); then
    echo "push: refused - the image does not fit a board it is built for; the line above names the board and the overrun."
    exit 1
fi
if [ -n "$(git -C "$root" status --porcelain)" ]; then
    echo "push: refused - the tree is not clean, so what is pushed would not be the tree that was built:"
    git -C "$root" status --porcelain | head -10
    exit 1
fi
export GIT_SSH_COMMAND="ssh -i $HOME/.ssh/qareen_deploy -o IdentitiesOnly=yes -o StrictHostKeyChecking=accept-new"
# The URL lives in .git/config, not here: the repository name is one of the protected names and this file is
# tracked, so hardcoding it put the name in the tree and left check_protected red from the day this script landed.
url=$(git -C "$root" config --get qareen.pushurl)
[ -n "$url" ] || { echo "no push url: git config qareen.pushurl <url>" >&2; exit 1; }
# D155 on the path that actually opens. .githooks/pre-push carries the same check and its selftest passes, but this
# environment sets core.hooksPath to /dev/null (docs/GATES.md records it), so a push made here - and the raw `git push`
# beside it - is the one door with no check on it. On 2027-01-01 at 21:54:44 two device-changing commits went to main in
# one push: one run, for the head, the commit under it judged by nothing, and the verdicts gate red on main until the
# dispatcher repaired it at 22:14. The classification is check_verdicts.py's own needs_run(), through --push-check, so
# this script and the gate cannot drift.
remote_main=$(git -C "$root" ls-remote "$url" refs/heads/main | cut -f1)
if [ -z "$remote_main" ]; then
    echo "push: refused - the remote's main could not be read, so the commits this push carries cannot be classified."
    exit 1
fi
head=$(git -C "$root" rev-parse HEAD)
if [ "$remote_main" != "$head" ]; then
    if ! ( cd "$root" && python3 host/tests/check_verdicts.py --push-check "$remote_main" "$head" ); then
        echo "push: refused - this range carries more than one device-changing commit, and a push creates one run, for"
        echo "push: refused - its head. The commits named above would be judged by nothing until the dispatcher repairs"
        echo "push: refused - them, at the cost of a red run on main. Push them one at a time, in order."
        exit 1
    fi
fi
git -C "$root" push "$url" HEAD:main
