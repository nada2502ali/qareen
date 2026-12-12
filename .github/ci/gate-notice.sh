#!/usr/bin/env bash
# Put the gate set's own count where a reader can see it on a PASSING run.
#
# failure-summary.sh writes the gate line into the annotations when the step fails, and an annotation is the only part
# of a run this repository can read without admin rights. On a green run nothing is annotated, so the badge said
# "passing" and the number behind it - how many gates were read, how many are quarantined - was nowhere a reader could
# reach. A green claim has to state how many gates were read, or "passing" is a word about a run nobody can inspect.
#
# ::notice:: is the same channel at a level that does not fail the step, so a passing run carries its count.
set -u
log_dir=${CI_LOG_DIR:-/tmp}
shopt -s nullglob
files=($log_dir/ci-*.log)
GATE_LINE_RE='FAILED: gates:|gates: [0-9]+ in the set|READ [0-9]+ of [0-9]+'

gate_line=""
gate_src=""
# An empty glob expands to nothing, and `ls -tr` with no arguments lists the working directory - which is how this
# script first reported "grep: build-sim: Is a directory" instead of the absence sentence it exists to print.
if [ ${#files[@]} -eq 0 ]; then files=(); else files=($(ls -tr "${files[@]}")); fi
for f in "${files[@]}"; do
  hit=$(grep -E "$GATE_LINE_RE" "$f" | tail -1)
  if [ -n "$hit" ]; then gate_line=$hit; gate_src=${f#$log_dir/ci-}; gate_src=${gate_src%.log}; fi
done

if [ -n "$gate_line" ]; then
  printf '::notice::what the gate set measured, from the %s step: %s\n' "$gate_src" "$(printf '%s' "$gate_line" | sed -e 's/%/%25/g' -e 's/\r//g')"
else
  # Absence carries its own evidence: which directory was read and what was searched for.
  printf '::notice::no gate summary line in any step log under %s (searched for "%s"): this run did not print one\n' "$log_dir" "$GATE_LINE_RE"
fi
