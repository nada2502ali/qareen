#!/bin/bash
# Build a Joern CPG for a C tree.
# usage: cpg.sh <tree-dir> <out.cpg>
# versions proven: joern 4.0.703, JDK 17.0.21.1+2. See env.sh for the checks.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/env.sh"
TREE=${1:?usage: cpg.sh <tree-dir> <out.cpg>}
OUT=${2:?usage: cpg.sh <tree-dir> <out.cpg>}
[ -d "$TREE" ] || die "not a directory: $TREE"
mkdir -p "$(dirname "$OUT")"
"$JOERN/joern-parse" "$TREE" --language c --output "$OUT" >/dev/null
echo "cpg: $OUT ($(du -h "$OUT" | cut -f1)) from $TREE"
