#!/bin/bash
# Fresh-tree verification: unpack a tarball into a clean directory, build the CPG, run callers.sh.
# usage: verify-tip.sh <tarball> <function> [workdir]
# Use this rather than answering from a working tree: line numbers and caller sets move between commits.
# versions proven: joern 4.0.703, JDK 17.0.21.1+2, graphify 0.9.110
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/env.sh"
TB=${1:?usage: verify-tip.sh <tarball> <function> [workdir]}
FN=${2:?usage: verify-tip.sh <tarball> <function> [workdir]}
W=${3:-$(mktemp -d)}
mkdir -p "$W/tree"
tar xzf "$TB" -C "$W/tree" || die "cannot unpack $TB"
APPS=$(find "$W/tree" -type d -path '*components/qareen/src/apps' | head -1)
if [ -n "$APPS" ]; then ROOT=$(cd "$APPS/../../../.." && pwd)
else ROOT=$(find "$W/tree" -maxdepth 1 -mindepth 1 -type d | head -1); fi
[ -n "$ROOT" ] || die "no tree root under $W/tree"
echo "tree: $ROOT ($(find "$ROOT" -name '*.c' | wc -l) .c, $(find "$ROOT" -name '*.h' | wc -l) .h)"
bash "$HERE/cpg.sh" "$ROOT" "$W/tree.cpg" >/dev/null
bash "$HERE/callers.sh" "$ROOT" "$FN" "$W/tree.cpg"
