#!/bin/bash
# usage: build_feature_map.sh <qareen-tarball> [workdir]
# unpack -> Joern CPG -> call/resource dumps -> graphify -> feature_map.py -> feature-layer.json -> FEATURES.md
set -euo pipefail
TB=${1:?usage: build_feature_map.sh <tarball-or-tree-dir> [workdir]}
W=${2:-/tmp/fm-build}
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/env.sh"
rm -rf "$W"; mkdir -p "$W/tree" "$W/dump"
if [ -d "$TB" ]; then cp -a "$TB/." "$W/tree/"; else tar xzf "$TB" -C "$W/tree"; fi
if [ -d "$W/tree/components/qareen/src/apps" ]; then SRC=$W/tree
else
  APPSDIR=$(find "$W/tree" -type d -path '*components/qareen/src/apps' | head -1)
  [ -n "$APPSDIR" ] || { echo "tree root not found"; exit 1; }
  SRC=$(cd "$APPSDIR/../../../.." && pwd)
fi
# Fixed layout on purpose: graphify's merge prefixes every node id with "<parent-dir>_<tree-dir>::", so the
# same tree in two differently named workdirs yields two different merged.json files. Pinning the leaf path
# to $W/graph/qareen keeps the artefact byte-stable wherever the workdir lives (build_layer.py then
# normalises the prefix to "qareen::").
mkdir -p "$W/graph/qareen"
cp -a "$SRC/." "$W/graph/qareen/"
ROOT=$W/graph/qareen
echo "tree: $ROOT ($(find "$ROOT" -name '*.c' | wc -l) .c, $(find "$ROOT" -name '*.h' | wc -l) .h)"
CPG=$W/qareen.cpg
"$JOERN/joern-parse" "$ROOT" --language c --output "$CPG" >/dev/null
echo "cpg: $(du -h "$CPG" | cut -f1)"
for s in edges res dump; do
  sed -e "s|/downloads/qareen-head.cpg|$CPG|" -e "s|/downloads/cpg-dump/|$W/dump/|" "$HERE/sc/$s.sc" > "$W/$s.sc"
  "$JOERN/joern" --script "$W/$s.sc" 2>/dev/null | tail -1
done
(cd "$ROOT" && "$GV" update . >/dev/null 2>&1) || { echo "graphify update failed"; exit 1; }
echo "graphify: $(python3 -c "import json;g=json.load(open('$ROOT/graphify-out/graph.json'));print(len(g['nodes']),'nodes',len(g['links']),'edges')")"
FM_ROOT=$ROOT FM_DUMP=$W/dump python3 "$HERE/feature_map.py" >/dev/null
GV=$GV python3 "$HERE/build_layer.py" "$ROOT" "$W/dump"
mkdir -p "$ROOT/graphify-out"
python3 "$HERE/feature_md.py" "$W/dump/features.json" "$ROOT/graphify-out/FEATURES.md" | tail -1
cp "$W/dump/features.json" "$ROOT/graphify-out/features.json"
echo "done: $ROOT/graphify-out/{features.json,feature-layer.json,merged.json,FEATURES.md}"
