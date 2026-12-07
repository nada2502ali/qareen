#!/bin/bash
# usage: build_feature_map.sh <qareen-tarball> [workdir]
# unpack -> Joern CPG -> call/resource dumps -> graphify -> feature_map.py -> feature-layer.json -> FEATURES.md
set -euo pipefail
TB=${1:?usage: build_feature_map.sh <tarball> [workdir]}
W=${2:-/tmp/fm-build}
HERE=$(cd "$(dirname "$0")" && pwd)
export JAVA_HOME=${JAVA_HOME:-/tmp/jdk}
export PATH=$JAVA_HOME/bin:$PATH
JOERN=${JOERN:-/tmp/joern/joern-cli}
GV=${GV:-/tmp/gv/bin/graphify}
rm -rf "$W"; mkdir -p "$W/tree" "$W/dump"
tar xzf "$TB" -C "$W/tree"
if [ -d "$W/tree/components/qareen/src/apps" ]; then
  ROOT=$W/tree
else
  APPSDIR=$(find "$W/tree" -type d -path '*components/qareen/src/apps' | head -1)
  [ -n "$APPSDIR" ] || { echo "tree root not found"; exit 1; }
  ROOT=$(cd "$APPSDIR/../../../.." && pwd)
fi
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
python3 "$HERE/build_layer.py" "$ROOT" "$W/dump"
mkdir -p "$ROOT/graphify-out"
python3 "$HERE/feature_md.py" "$W/dump/features.json" "$ROOT/graphify-out/FEATURES.md" | tail -1
cp "$W/dump/features.json" "$ROOT/graphify-out/features.json"
echo "done: $ROOT/graphify-out/{features.json,feature-layer.json,merged.json,FEATURES.md}"
