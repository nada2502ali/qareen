#!/bin/bash
# Regenerate the repo graph from a clean archive of the tip, twice, and refuse to call it done
# unless the two runs agree byte for byte.
#
# Three properties this script exists to guarantee, in the order they can go wrong:
#
# 1. Scope. The CPG is built from components/ host/ and tools/, and nothing else. On the full
#    tree 715 of 3897 nodes were docs/ and 97 .github/, all of them leaves with no call edges,
#    which dilutes the one question the graph is for - who calls what across files. tools/ stays
#    because build-time relationships are real relationships. The cost: the prose that explains
#    why a file exists is no longer in the graph, so a design question still means reading
#    docs/. The feature layer is unaffected (16 features, 177 uses, 0 unmatched either way).
#
# 2. Determinism, checked on every run rather than proved once in a research run. A graph that
#    changes bytes on every run makes every commit dirty, and that is worse than a missing
#    graph: it trains everyone to ignore the diff. The two runs use differently named workdirs
#    on purpose, because graphify's merge prefixes every node id with the tree's parent path and
#    used to bake the checkout name into the artefact (build_feature_map.sh pins the leaf path
#    and build_layer.py normalises the prefix; this is the check that those two still work).
#
# 3. Coverage. Joern silently drops a .c file it cannot parse. On the tip that was 37 of 119:
#    every file under host/tests/, the six font data files and hb_manifest_gen.c. A graph that
#    loses a third of the tree and says nothing is the failure mode this check exists for, so
#    the parsed count is compared against the tracked count and a shortfall fails the run.
#    Joern is authoritative for the files it parsed, not for the tree.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(git -C "$HERE" rev-parse --show-toplevel)
W=${GRAPH_WORK:-/tmp/qareen-graph}
SCOPE_DIRS="components host tools"
# Measured on 116db38: 82 of 119 .c files parsed (69%). The floor is below that, not at it, so a
# file that stops parsing is caught without making every commit depend on today's exact count.
COVERAGE_MIN=${GRAPH_COVERAGE_MIN:-60}
ARTIFACTS="graph.json merged.json features.json FEATURES.md"
CHECKED="graph.json feature-layer.json merged.json features.json FEATURES.md"

bash "$HERE/check-tools.sh" || exit 2

rm -rf "$W" && mkdir -p "$W"
TB=$W/qareen-head.tar.gz
bash "$HERE/make-archive.sh" "$TB"

# Unpack the tip once and keep only the scoped directories. The pipeline copies what it is given
# into its pinned tree, so handing it this directory is the whole of the scope decision.
mkdir -p "$W/src"
tar xzf "$TB" -C "$W/src"
SRC=$(find "$W/src" -maxdepth 1 -mindepth 1 -type d | head -1)
[ -n "$SRC" ] || { echo "graph: the archive has no top-level directory" >&2; exit 1; }
mkdir -p "$W/scope"
for d in $SCOPE_DIRS; do
    [ -d "$SRC/$d" ] || { echo "graph: the archive has no $d/, so the scope list and the tree disagree" >&2; exit 1; }
    cp -a "$SRC/$d" "$W/scope/$d"
done
tracked_c=$(find "$W/scope" -name '*.c' | wc -l)
echo "graph: scope $SCOPE_DIRS ($tracked_c .c tracked)"

run_once() {
    local tag=$1
    bash "$HERE/build_feature_map.sh" "$W/scope" "$W/$tag" >"$W/$tag.log" 2>&1 || {
        echo "graph: the pipeline failed on run $tag; last lines:" >&2
        tail -5 "$W/$tag.log" >&2
        exit 1
    }
    local out=$W/$tag/graph/qareen/graphify-out
    local f
    for f in $CHECKED; do
        [ -f "$out/$f" ] || { echo "graph: run $tag produced no $f" >&2; exit 1; }
    done
    bash "$HERE/coverage.sh" "$W/$tag/dump/methods.tsv" "$tracked_c" "$COVERAGE_MIN" || exit 1
    ( cd "$out" && sha256sum $CHECKED ) > "$W/$tag.sha"
}

run_once a
run_once b
if ! diff -q "$W/a.sha" "$W/b.sha" >/dev/null; then
    echo "graph: two clean runs in differently named workdirs disagree, so this is not a reproducible graph:" >&2
    diff "$W/a.sha" "$W/b.sha" >&2 || true
    exit 1
fi

mkdir -p "$ROOT/graphify-out"
for f in $ARTIFACTS; do
    cp "$W/a/graph/qareen/graphify-out/$f" "$ROOT/graphify-out/$f"
done
echo "graph: two runs identical, artifacts copied to graphify-out/ ($(cut -d' ' -f1 "$W/a.sha" | head -1 | cut -c1-12) graph.json)"
# graphify-out/ is not tracked (commit 3e2c1a79 took it out of the repo), so the age of the map cannot be read
# from git history for that path - it froze at the commit that untracked it and said "1319 commits behind"
# forever. This file is the record: the commit the graph was built from and the day it was built, tracked.
printf '%s %s\n' "$(git -C "$ROOT" rev-parse HEAD)" "$(date +%Y-%m-%d)" > "$HERE/built-at.txt"
echo "graph: recorded $(cat "$HERE/built-at.txt") in host/tools/graph/built-at.txt"
