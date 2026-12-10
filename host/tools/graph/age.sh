#!/bin/sh
# How old the committed code graph is, in the only unit that means anything: commits.
#
# This is a reporter, not a gate. The graph is built by Joern, and Joern is not on every box, so a gate that
# refuses a push until the graph is regenerated is a wall nobody on this machine can take down - the same
# defect as a check nobody runs, seen from the other side. What it does instead is state the age every time a
# push runs, so the map's freshness is never a thing anyone has to remember: the promise is "current whenever
# regenerated, and its age always stated".
#
# The recorded tip is not a file that can drift from the graph: it is the commit that last changed graphify-out,
# read from git itself. Regenerating the graph moves that commit, and nothing else does.
set -u
root=$(cd "$(dirname "$0")/../../.." && pwd)
cd "$root" || exit 0
tip=$(git log -1 --format=%H -- graphify-out 2>/dev/null) || tip=""
if [ -z "$tip" ]; then
    echo "graph: no committed graph to date"
    exit 0
fi
short=$(git log -1 --format=%h -- graphify-out)
when=$(git log -1 --format=%cs -- graphify-out)
behind=$(git rev-list --count "$tip"..HEAD 2>/dev/null) || behind="?"
head=$(git rev-parse --short HEAD)
echo "graph: last regenerated in $short on $when, $behind commits behind HEAD ($head)"
exit 0
