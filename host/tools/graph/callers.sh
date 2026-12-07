#!/bin/bash
# Caller list for one C function, from a Joern CPG, cross-checked against graphify on the same tree.
# usage: callers.sh <tree-dir> <function> [cpg]
#   no cpg given -> one is built into a temp dir (joern-parse, about 20-30s on a 120-file tree)
# Output: DEFINITIONS, CALLERS (file:line), CALL SITES, then graphify's affected list and the files
# where the two disagree. Joern is authoritative for callers; graphify drops edges silently.
# versions proven: joern 4.0.703, JDK 17.0.21.1+2, graphify 0.9.110
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/env.sh"
TREE=${1:?usage: callers.sh <tree-dir> <function> [cpg]}
FN=${2:?usage: callers.sh <tree-dir> <function> [cpg]}
CPG=${3:-}
[ -d "$TREE" ] || die "not a directory: $TREE"
TMP=$(mktemp -d); trap 'rm -rf "$TMP"' EXIT
if [ -z "$CPG" ]; then
  CPG=$TMP/tree.cpg
  bash "$HERE/cpg.sh" "$TREE" "$CPG" >/dev/null
fi
[ -f "$CPG" ] || die "no cpg at $CPG"

cat > "$TMP/q.sc" <<EOF
importCpg("$CPG")
import java.io._
val out = new PrintWriter("$TMP/rows.tsv")
val n = "$FN"
cpg.method.name(n).foreach { m => out.println("def\t" + m.filename + "\t" + m.lineNumber.getOrElse(0) + "\t" + m.name) }
cpg.method.name(n).caller.foreach { c => out.println("caller\t" + c.filename + "\t" + c.lineNumber.getOrElse(0) + "\t" + c.name) }
cpg.call.name(n).foreach { c => out.println("site\t" + c.method.filename + "\t" + c.method.lineNumber.getOrElse(0) + "\t" + c.method.name) }
out.close()
println("rows written")
EOF
"$JOERN/joern" --script "$TMP/q.sc" 2>/dev/null | grep -v '^Overlay\|^The graph\|^Creating\|^Loading\|^Project\|^closing\|^executing' || true
[ -s "$TMP/rows.tsv" ] || die "joern produced no rows for $FN (no such function in this CPG?)"

p() { awk -F'\t' -v k="$1" '$1==k {print "  " $4 "()  " $2 ":" $3}' "$TMP/rows.tsv" | sort -u; }
echo "== DEFINITIONS OF $FN [joern]";  p def    | sed 's/()//' | sed 's/^  [a-zA-Z_0-9]*  //'
echo "== CALLERS OF $FN [joern]";      p caller
echo "== CALL SITES [joern]";          p site

echo "== GRAPHIFY [same tree]"
if [ -z "$GV" ]; then
  echo "  skipped: GV is not set (set GV to the graphify binary to cross-check)"
elif [ ! -f "$TREE/graphify-out/graph.json" ]; then
  echo "  skipped: no graphify-out/graph.json in $TREE (run: cd $TREE && graphify update .)"
else
  ( cd "$TREE" && "$GV" affected "$FN" --relation calls --depth 1 2>&1 | head -20 )
  ( cd "$TREE" && "$GV" affected "$FN" --relation calls --depth 1 2>/dev/null ) \
    | grep -oE '[A-Za-z0-9_./-]+\.(c|h)\b' | sort -u > "$TMP/gv.txt"
  awk -F'\t' '$1=="caller" {print $2}' "$TMP/rows.tsv" | sort -u > "$TMP/joern.txt"
  if [ ! -s "$TMP/gv.txt" ]; then
    echo "  DISAGREEMENT: graphify returned no file paths for this symbol; joern lists $(wc -l < "$TMP/joern.txt") caller file(s)"
  else
    ONLY=$(comm -23 "$TMP/joern.txt" "$TMP/gv.txt")
    EXTRA=$(comm -13 "$TMP/joern.txt" "$TMP/gv.txt")
    if [ -z "$ONLY" ] && [ -z "$EXTRA" ]; then echo "  AGREE on the caller file set ($(wc -l < "$TMP/joern.txt") file(s))"
    else
      [ -n "$ONLY" ] && { echo "  IN JOERN, NOT IN GRAPHIFY:"; echo "$ONLY" | sed 's/^/    /'; }
      [ -n "$EXTRA" ] && { echo "  IN GRAPHIFY, NOT IN JOERN:"; echo "$EXTRA" | sed 's/^/    /'; }
    fi
  fi
fi
