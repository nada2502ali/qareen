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
# The record regen.sh writes is the only thing that can date the map: graphify-out/ is untracked since
# 3e2c1a79, so asking git for the last commit that changed that path answers with the commit that
# untracked it, and the age stops moving while the graph is rebuilt nightly. The record is the tip the
# graph was built from; the fallback below is the old rule, kept for a tree that has no record yet.
RECORD=$root/host/tools/graph/built-at.txt
tip=""; when=""
if [ -f "$RECORD" ]; then
    tip=$(cut -d' ' -f1 "$RECORD" 2>/dev/null)
    when=$(cut -d' ' -f2 "$RECORD" 2>/dev/null)
fi
if [ -z "$tip" ]; then
    tip=$(git log -1 --format=%H -- graphify-out 2>/dev/null) || tip=""
    when=$(git log -1 --format=%cs -- graphify-out 2>/dev/null)
fi
if [ -z "$tip" ]; then
    echo "graph: no graph has been built here and no record of one"
    exit 0
fi
short=$(git rev-parse --short "$tip" 2>/dev/null) || short=$(echo "$tip" | cut -c1-8)
behind=$(git rev-list --count "$tip"..HEAD 2>/dev/null) || behind="?"
head=$(git rev-parse --short HEAD)
echo "graph: last regenerated in $short on $when, $behind commits behind HEAD ($head)"
exit 0
