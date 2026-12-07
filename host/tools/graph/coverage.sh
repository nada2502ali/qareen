#!/bin/bash
# How much of the tree the CPG actually holds. Joern drops a .c file it cannot parse and says
# nothing, so a graph can quietly lose a third of the tree - on 116db38 it was 37 of 119, every
# file under host/tests/ plus the six font data files and hb_manifest_gen.c. This is the check
# that makes the loss visible instead of silent.
#
# usage: coverage.sh <methods.tsv> <tracked-c-count> [floor-percent]
#   methods.tsv is the dump from sc/dump.sc: <name>\t<file>:<line> per defined function.
#   The count is distinct .c files that contributed at least one function, which is what the
#   graph can answer questions about; a parsed file with no functions is no loss to a call graph.
# Exit 1 when the parsed share is under the floor, so a caller can fail the run on it.
set -uo pipefail
M=${1:?usage: coverage.sh <methods.tsv> <tracked-c-count> [floor-percent]}
TRACKED=${2:?usage: coverage.sh <methods.tsv> <tracked-c-count> [floor-percent]}
FLOOR=${3:-60}
[ -f "$M" ] || { echo "coverage: no methods dump at $M" >&2; exit 2; }
case "$TRACKED" in ''|*[!0-9]*) echo "coverage: tracked count is not a number: $TRACKED" >&2; exit 2 ;; esac
case "$FLOOR" in ''|*[!0-9]*) echo "coverage: floor is not a number: $FLOOR" >&2; exit 2 ;; esac
PARSED=$(cut -f2 "$M" | sed 's/:[0-9]*$//' | sort -u | grep -c '\.c$' || true)
echo "coverage: joern parsed $PARSED of $TRACKED .c files ($(( TRACKED > 0 ? PARSED * 100 / TRACKED : 0 ))%), floor ${FLOOR}%"
if [ "$TRACKED" -gt 0 ] && [ $(( PARSED * 100 )) -lt $(( TRACKED * FLOOR )) ]; then
    echo "coverage: under the floor - the graph is missing files it cannot tell you about" >&2
    exit 1
fi
exit 0
