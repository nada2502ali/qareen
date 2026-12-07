#!/bin/bash
# Regenerate the repo graph from a clean archive of the tip, twice, and refuse to call it done
# unless the two runs agree byte for byte.
#
# A graph that changes bytes on every run would make every commit dirty, and that is worse than a
# missing graph: it trains everyone to ignore the diff. So determinism is checked here, every
# time, rather than proved once in a research run.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(git -C "$HERE" rev-parse --show-toplevel)
W=${GRAPH_WORK:-/tmp/qareen-graph}

bash "$HERE/check-tools.sh" || exit 2

rm -rf "$W" && mkdir -p "$W"
TB=$W/qareen-head.tar.gz
bash "$HERE/make-archive.sh" "$TB"

run_once() {
    local tag=$1
    bash "$HERE/build_feature_map.sh" "$TB" "$W/$tag" >"$W/$tag.log" 2>&1 || {
        echo "graph: the pipeline failed on $tag; last lines:" >&2
        tail -5 "$W/$tag.log" >&2
        exit 1
    }
    local root
    root=$(find "$W/$tag/tree" -maxdepth 2 -type d -name qareen | head -1)
    [ -n "$root" ] || root=$W/$tag/tree
    for f in graph.json merged.json features.json FEATURES.md; do
        [ -f "$root/graphify-out/$f" ] || { echo "graph: $tag produced no $f" >&2; exit 1; }
    done
    ( cd "$root/graphify-out" && sha256sum graph.json merged.json features.json FEATURES.md ) > "$W/$tag.sha"
}

run_once a
run_once b
if ! diff -q "$W/a.sha" "$W/b.sha" >/dev/null; then
    echo "graph: two clean runs disagree, so this is not a reproducible graph:" >&2
    diff "$W/a.sha" "$W/b.sha" >&2 || true
    exit 1
fi

# The four artifacts the repository keeps. The cache and the HTML stay out (gitignore).
root=$(find "$W/a/tree" -maxdepth 2 -type d -name qareen | head -1)
[ -n "$root" ] || root=$W/a/tree
mkdir -p "$ROOT/graphify-out"
for f in graph.json merged.json features.json FEATURES.md; do
    cp "$root/graphify-out/$f" "$ROOT/graphify-out/$f"
done
echo "graph: two runs identical, $(cut -d' ' -f1 "$W/a.sha" | head -1 | cut -c1-12) graph.json, artifacts copied"
