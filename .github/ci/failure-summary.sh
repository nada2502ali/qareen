#!/usr/bin/env bash
# Write the failing command's own words where a reader can actually find them.
#
# Not a sentence about what went wrong: the command, its exit code, and the command's own output.
#
# Two destinations, because they are readable by different things. $GITHUB_STEP_SUMMARY is the run
# summary a person sees in the browser. The `::error::` lines become check-run annotations, which are
# the only part of a failure this repository can be read from through the API without admin rights -
# the log endpoint answers "Must have admin rights to Repository" (Q800).
#
# Three lessons are built into the order of what goes out:
#   - GitHub keeps ten annotations per step and drops the rest silently, so the ones that carry the
#     reason are written first;
#   - a truncating channel that does not say it truncated lies about completeness, so every annotation
#     here says how many lines it left out;
#   - the line that says why comes BEFORE the verdict that failed, so the thirty lines before the first
#     failure marker go out beside the forty-line tail. The host job at 9526e533 cost two runs to learn
#     that: its forty-line tail held only warnings from the suites that passed.
set -u
summary=${GITHUB_STEP_SUMMARY:-/dev/stdout}
shopt -s nullglob
# CI_LOG_DIR exists so this script can be run over fixtures: a check that proves the reservation holds has to hand it
# logs it made, and a script that can only read /tmp can only be tested against whatever /tmp happens to hold.
log_dir=${CI_LOG_DIR:-/tmp}
files=($log_dir/ci-*.log)

if [ ${#files[@]} -eq 0 ]; then
  echo "::error::no step wrote an output file, so whatever failed failed before it ran a wrapped command"
  {
    echo "### what failed"
    echo
    echo "No step wrote an output file, so whatever failed failed before it ran a wrapped command"
    echo "(an action, a setup step, or a command that could not start)."
  } >> "$summary"
  exit 0
fi

last=$(ls -t "${files[@]}" | head -1)

# Which command actually failed, which is not the newest log. A step runs several targets (each.sh runs five) and does
# not stop at the first failure, so on the run at 4f588e31 the newest log was applayer's - exit 0, 11 cases green - and
# the summary described that step while the gate set, six lines earlier in the list, was the one that failed. The
# failing log is the one whose recorded exit code is not zero; the newest log is only the fallback for a step that
# records no codes at all.
#
# Newest failing first, not oldest: a step whose gate set failed writes its gate line into the gate set's own log, and
# taking the oldest failing log made that log "the failing command" - so the reservation below spent a second copy of
# the gate line on the context and the tail, and the target whose reasons a reader needs got no annotation at all. The
# gate line is read out of every log by its own loop below; this one is choosing the command to show.
for f in $(ls -t "${files[@]}"); do
  n=${f#"$log_dir"/ci-}; n=${n%.log}
  r=$(cat "$log_dir/ci-$n.rc" 2>/dev/null || echo "")
  if [ -n "$r" ] && [ "$r" != "0" ]; then last=$f; break; fi
done

# The line that describes the whole step, found before anything else and emitted first.
#
# This step runs several commands (each.sh runs five targets), each writing its own log, and the summary used to be
# written from the newest one alone - so on the run at f1f6720a the gate set's own line, "FAILED: gates: 116 in the set,
# at tree ...; READ 116 of 116; ... 2 UNRUN", sat in an earlier target's log, was never annotated, and the annotations
# read as seven applayer failures with nothing saying what the set had measured. A cap on how much a step may say must
# never be the reason the line saying what it measured is the one that goes.
GATE_LINE_RE='FAILED: gates:|gates: [0-9]+ in the set|READ [0-9]+ of [0-9]+'
gate_line=""
gate_src=""
for f in $(ls -tr "${files[@]}"); do
  hit=$(grep -E "$GATE_LINE_RE" "$f" | tail -1)
  if [ -n "$hit" ]; then gate_line=$hit; gate_src=${f#"$log_dir"/ci-}; gate_src=${gate_src%.log}; fi
done
if [ -n "$gate_line" ]; then
  echo "::error::what the gate set measured, from the $gate_src step's own output: $(printf '%s' "$gate_line" | sed -e 's/%/%25/g' -e 's/\r//g')"
else
  echo "::error::no gate summary line (\"FAILED: gates: ... READ x of y ...\") appears in any wrapped command's output at all: this run did not reach the line that states what the set read"
fi
name=${last#"$log_dir"/ci-}; name=${name%.log}
rc=$(cat "$log_dir/ci-$name.rc" 2>/dev/null || echo "not recorded")
cmd=$(head -1 "$last")
total=$(wc -l < "$last")

# Everything written to the annotation channel says how much of the log it represents, because the
# channel drops what it cannot hold and says nothing about it.
esc() { printf '%s' "$1" | sed -e 's/%/%25/g' -e 's/\r//g'; }
join() { awk 'NR > 1 { printf "%%0A" } { printf "%s", $0 }'; }

# 1. The context around the first failure marker: this is the one that usually holds the reason.
# The first marker of any kind is often the runner's own summary, printed after the output it summarises, so the
# window is centred on the first line that is the tool's own words - an error: line or a suite's FAIL line - and
# only falls back to any marker when there is none.
marker=$(grep -nE '(error:|FAIL )' "$last" | head -1 | cut -d: -f1)
[ -n "$marker" ] || marker=$(grep -nE '(Error [0-9]|FAILED|failed:|undefined reference|cannot find|out of memory|Killed)' "$last" | head -1 | cut -d: -f1)
if [ -n "$marker" ]; then
  # Forty after the marker, not five: a suite's failure is a block of lines - four FAILs and then whatever the suite
  # chose to print about them - and a five-line window ends before the part that explains it (Q820).
  from=$((marker - 30)); [ "$from" -lt 1 ] && from=1
  to=$((marker + 40)); [ "$to" -gt "$total" ] && to=$total
  # A window that runs past the end of a short log said "lines 1-42 of 6 ... -36 lines after it not shown here", which
  # is a sentence about a reading that did not happen. Clamped, and the dropped-lines clause only when there are some.
  dropped=$((total - to)); [ "$dropped" -lt 0 ] && dropped=0
  ctx=$(sed -n "${from},${to}p" "$last" | sed -e 's/%/%25/g' -e 's/\r//g' | join)
  if [ "$dropped" -gt 0 ]; then
    echo "::error::lines $from-$to of $total, around the first failure marker at line $marker ($dropped lines after it not shown here): $ctx"
  else
    echo "::error::lines $from-$to of $total, around the first failure marker at line $marker, to the end of the log: $ctx"
  fi
fi

# 2. The tail, with the count of what it dropped.
wide=$(tail -40 "$last" | sed -e 's/%/%25/g' -e 's/\r//g' | join)
if [ "$total" -gt 40 ]; then
  echo "::error::last 40 of $total lines ($((total - 40)) dropped, and this step keeps 10 annotations so the others below are cut too): $wide"
else
  echo "::error::all $total lines of the failing step: $wide"
fi

# 3. What failed, and the command that did it.
echo "::error::step $name exited $rc running: $(esc "$cmd")"

# 4. The lines the log marks as errors, one per annotation, at most three - three and not four, because one of the ten
# annotations this channel keeps is now spent on the gate summary line above, and a cap that fills every slot with
# whatever came first is how the line that describes the step got dropped in the first place.
grep -nE '(error:|Error [0-9]|FAILED|FAIL |failed:|undefined reference|cannot find|out of memory|Killed)' "$last" | head -3 | while IFS= read -r line; do
  echo "::error::$(esc "$line")"
done
markers=$(grep -cE '(error:|Error [0-9]|FAILED|FAIL |failed:|undefined reference|cannot find|out of memory|Killed)' "$last" || true)
if [ "$markers" -eq 0 ]; then
  # "3 shown at most, out of 0" is a sentence that contradicts itself, and a reader spends a round deciding which half
  # to believe. Zero is its own sentence, and it is the one that says the failing command printed no marker at all.
  # A command that printed six lines and no marker is a command a reader can be handed whole. The count alone says
  # "nothing to see here", which is what this run said about the one command that had failed.
  if [ "$total" -le 12 ]; then
    echo "::error::no failure-marker lines in the failing command's $total lines, so here are all of them: $(sed -e 's/%/%25/g' -e 's/\r//g' "$last" | join)"
  else
    echo "::error::(no failure-marker lines in the failing command's $total lines; one slot of the ten is kept for the gate summary line, which is emitted first and never dropped)"
  fi
else
  echo "::error::(3 failure-marker lines shown above at most, out of $markers in $total lines; one slot of the ten is kept for the gate summary line, which is emitted first and never dropped)"
fi

{
  echo "### what failed"
  echo
  echo "Step: \`$name\`  Exit code: \`$rc\`"
  echo
  echo "The command, from the step's own first line:"
  echo '```'
  echo "$cmd"
  echo '```'
  if [ -n "$marker" ]; then
    echo "Lines $from-$to of $total, around the first failure marker at line $marker:"
    echo '```'
    sed -n "${from},${to}p" "$last"
    echo '```'
  fi
  echo "Its own last 80 lines (of $total):"
  echo '```'
  tail -80 "$last"
  echo '```'
  # The mutation target records the commit and the time it ran green; on a failure the file holds
  # whatever the last green run wrote, which is worth showing beside the failure rather than instead.
  if [ "${name#mutation}" != "$name" ] && [ -f docs/AUDIT/mutation-last-run.txt ]; then
    echo "docs/AUDIT/mutation-last-run.txt as this tree holds it:"
    echo '```'
    cat docs/AUDIT/mutation-last-run.txt
    echo '```'
  fi
  for f in "${files[@]}"; do
    [ "$f" = "$last" ] && continue
    other=${f#$log_dir/ci-}; other=${other%.log}
    echo "<details><summary><code>$other</code> - rc $(cat "$log_dir/ci-$other.rc" 2>/dev/null || echo '?'), $(wc -l < "$f") lines</summary>"
    echo
    echo '```'
    tail -10 "$f"
    echo '```'
    echo "</details>"
  done
} >> "$summary"
