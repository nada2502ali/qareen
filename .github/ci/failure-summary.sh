#!/usr/bin/env bash
# Write the failing command's own last lines to the run summary.
#
# Not a sentence about what went wrong: the command, its exit code, and its output, because the
# point of the summary is to make a red readable without the log endpoint, which this repository
# does not have access to. The step that failed is the last one that wrote a file.
set -u
summary=${GITHUB_STEP_SUMMARY:-/dev/stdout}
shopt -s nullglob
files=(/tmp/ci-*.log)
{
  echo "### what failed"
  echo
  if [ ${#files[@]} -eq 0 ]; then
    echo "No step wrote an output file, so whatever failed failed before it ran a wrapped command"
    echo "(an action, a setup step, or a command that could not start)."
    exit 0
  fi
  last=$(ls -t "${files[@]}" | head -1)
  name=${last#/tmp/ci-}; name=${name%.log}
  rc=$(cat "/tmp/ci-$name.rc" 2>/dev/null || echo "not recorded")
  echo "Step: \`$name\`  Exit code: \`$rc\`"
  echo
  echo "The command, from the step's own first line:"
  echo '```'
  head -1 "$last"
  echo '```'
  echo "Its own last 80 lines:"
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
    other=${f#/tmp/ci-}; other=${other%.log}
    echo "<details><summary><code>$other</code> - rc $(cat "/tmp/ci-$other.rc" 2>/dev/null || echo '?'), $(wc -l < "$f") lines</summary>"
    echo
    echo '```'
    tail -10 "$f"
    echo '```'
    echo "</details>"
  done
} >> "$summary"
