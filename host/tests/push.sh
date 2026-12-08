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
QAREEN_ROOT="$root" bash "$root/host/tests/device_build.sh"
if [ $? -ne 0 ]; then
    echo "push: refused - device-build did not pass, so this tree has not been compiled for the chip."
    exit 1
fi
if [ -n "$(git -C "$root" status --porcelain)" ]; then
    echo "push: refused - the tree is not clean, so what is pushed would not be the tree that was built:"
    git -C "$root" status --porcelain | head -10
    exit 1
fi
export GIT_SSH_COMMAND="ssh -i $HOME/.ssh/qareen_deploy -o IdentitiesOnly=yes -o StrictHostKeyChecking=accept-new"
git -C "$root" push git@github.com:nada2502ali/qareen.git HEAD:main
