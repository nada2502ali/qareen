#!/usr/bin/env bash
# Run one CI step and keep what it said where the failure summary can find it.
#
# A red in this workflow used to be unreadable from outside the web UI: the log endpoint answers
# "Must have admin rights", so an agent or a reader with the API could see that a job failed and
# never which command or why. Every substantive step now runs through here, which writes the
# command it ran, the command's own output and its exit code to /tmp/ci-<name>.{log,rc}, and
# failure-summary.sh writes the last of those into the run summary, which is readable.
#
#   bash .github/ci/step.sh mutation "cd host/render && make mutation"
set -o pipefail
name=$1
shift
cmd="$*"
log="/tmp/ci-$name.log"
printf '$ %s\n' "$cmd" > "$log"
eval "$cmd" 2>&1 | tee -a "$log"
rc=${PIPESTATUS[0]}
printf '%s\n' "$rc" > "/tmp/ci-$name.rc"
exit "$rc"
