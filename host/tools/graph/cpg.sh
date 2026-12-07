#!/bin/bash
# Build a Joern CPG for a C tree, with the include paths this tree needs and a coverage report.
# usage: cpg.sh <tree-dir> <out.cpg>
# Two facts about c2cpg that cost an evening to find:
#  1. it drops any file whose #include cannot be resolved, silently, and reports no error (82 of 119 .c here);
#  2. it drops any path with a component named exactly "tests", also silently (all 29 files in host/tests).
#     build_feature_map.sh renames host/tests to host/testsuite in its private copy for that reason; call it
#     with a tree where that has already been done, or the test callers will be missing without a warning.
# Coverage is printed as parsed/total .c so a silent drop is visible.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/env.sh"
TREE=${1:?usage: cpg.sh <tree-dir> <out.cpg>}
OUT=${2:?usage: cpg.sh <tree-dir> <out.cpg>}
[ -d "$TREE" ] || die "not a directory: $TREE"
mkdir -p "$(dirname "$OUT")"
ARGS=()
for d in host/port/include components/qareen/include host/render; do
  [ -d "$TREE/$d" ] && ARGS+=(--include "$TREE/$d")
done
while IFS= read -r d; do ARGS+=(--include "$d"); done < <(find "$TREE" -type d -path '*cbmc/*/stub' 2>/dev/null)
"$JOERN/c2cpg.sh" "$TREE" -o "$OUT" "${ARGS[@]:-}" --report-json --report-json-file "$OUT.report.json" >/dev/null
python3 - "$TREE" "$OUT.report.json" <<'PY'
import json,sys,subprocess
tree,rep=sys.argv[1],sys.argv[2]
d=json.load(open(rep)); s=d.get('summary',{})
parsed=[f['path'] for f in d.get('files',[]) if f.get('parsed') and f['path'].endswith('.c')]
total=int(subprocess.run(['bash','-c',"find '%s' -name '*.c' -not -path '*graphify-out*' | wc -l"%tree],capture_output=True,text=True).stdout.strip())
print("cpg: %s (%s) files %s, parsed .c %d of %d, errors %s, warnings %s"%(sys.argv[2].replace('.report.json',''),'',s.get('files'),len(parsed),total,s.get('errors'),s.get('warnings')))
missing=sorted(set(['']))
if len(parsed)<total:
    print("cpg: COVERAGE %.0f%% - %d .c files were not parsed; a silent drop is the usual reason"%(100.0*len(parsed)/max(total,1),total-len(parsed)))
PY
