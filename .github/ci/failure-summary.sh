#!/usr/bin/env bash
# Write the failing command's own last lines where a reader can actually find them.
#
# Not a sentence about what went wrong: the command, its exit code, and the command's own output.
#
# Two destinations, because they are readable by different things. $GITHUB_STEP_SUMMARY is the run
# summary a person sees in the browser. The `::error::` lines become check-run annotations, which are
# the only part of a failure this repository can be read from through the API without admin rights -
# the log endpoint answers "Must have admin rights to Repository" and the annotation used to carry an
# exit code and nothing else (Q800). A summary alone was written first and the red stayed unreadable
# from the API, which is the same defect one layer in.
set -u
summary=${GITHUB_STEP_SUMMARY:-/dev/stdout}
shopt -s nullglob
files=(/tmp/ci-*.log)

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
name=${last#/tmp/ci-}; name=${name%.log}
rc=$(cat "/tmp/ci-$name.rc" 2>/dev/null || echo "not recorded")
cmd=$(head -1 "$last")
tail80=$(tail -80 "$last")

# The annotations: the command and its exit code first, then the lines it ended with. GitHub renders a
# workflow command from stdout, so these go to stdout and not into the summary file.
esc() { printf '%s' "$1" | sed -e 's/%/%25/g' -e 's/\r//g'; }
# First, because GitHub keeps ten annotations per step and drops the rest silently: a compiler diagnostic
# spans the caret and the source line and the eight-line tail can start in the middle of it, so the last
# forty lines go out as one annotation with the newlines escaped, before anything else can take its place.
#
# The count of what was left out is part of the message. A truncating channel that does not say it truncated
# is a channel that lies about completeness, which is the same defect as a count over the wrong population or
# a report that read only the last line (Q800). Every annotation written here says how many lines it dropped.
total=$(wc -l < "$last")
wide=$(tail -40 "$last" | sed -e 's/%/%25/g' -e 's/\r//g' | awk 'NR > 1 { printf "%%0A" } { printf "%s", $0 }')
if [ "$total" -gt 40 ]; then
  echo "::error::last 40 of $total lines ($((total - 40)) dropped, and this step keeps 10 annotations so the others below are cut too): $wide"
else
  echo "::error::all $total lines of the failing step: $wide"
fi
echo "::error::step $name exited $rc running: $(esc "$cmd")"
# The last lines are the end of the story; the line that says why is often much earlier, so every
# line the log marks as an error goes out too. Eight annotations is what a reader can take, and the
# two sets together have been enough for every failure so far - when they are not, this is the place
# to widen, not the place to guess.
tail -8 "$last" | while IFS= read -r line; do
  [ -n "$line" ] || continue
  echo "::error::$(esc "$line")"
done
echo "::error::(8 lines of $total shown one per annotation above; the wide one at the top carries 40)"
grep -nE '(error:|Error [0-9]|FAILED|failed:|undefined reference)' "$last" | head -4 | while IFS= read -r line; do
  echo "::error::$(esc "$line")"
done

{
  echo "### what failed"
  echo
  echo "Step: \`$name\`  Exit code: \`$rc\`"
  echo
  echo "The command, from the step's own first line:"
  echo '```'
  echo "$cmd"
  echo '```'
  echo "Its own last 80 lines:"
  echo '```'
  echo "$tail80"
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
    other=${f#/tmp/ci-}; other=${other%.log}
    echo "<details><summary><code>$other</code> - rc $(cat "/tmp/ci-$other.rc" 2>/dev/null || echo '?'), $(wc -l < "$f") lines</summary>"
    echo
    echo '```'
    tail -10 "$f"
    echo '```'
    echo "</details>"
  done
} >> "$summary"
