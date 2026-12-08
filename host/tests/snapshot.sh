#!/bin/sh
# Produce a source-only snapshot of a commit, for anyone who measures the tree without git.
#
# Why: the audit's copies are extracted archives with no .git and no remote, so it cannot pull. `git archive`
# takes exactly the tracked files of a commit - no build output, no objects, no test artefacts, because ignored
# and untracked paths are never in the index - and it extracts without credentials.
#
# It is source-only in the narrow sense too: the paths below are excluded because they are not our source. They
# are vendored third-party demo/documentation/example assets and one generated graph, and between them they are
# most of the tree's bytes. Excluding them keeps the snapshot readable; it does not remove anything we wrote.
#
# Usage:
#   sh host/tests/snapshot.sh                 # HEAD, written to ./qareen-<sha>.tar.gz
#   sh host/tests/snapshot.sh <rev> <outdir>  # any commit, into a directory
#   SNAPSHOT_FULL=1 sh host/tests/snapshot.sh # everything tracked, no exclusions
#
# It prints the archive path, the commit it was made from and its size, so a report can quote them.
set -e
cd "$(dirname "$0")/../.."
rev=${1:-HEAD}
outdir=${2:-.}
sha=$(git rev-parse --short "$rev")
full=$(git rev-parse "$rev")
mkdir -p "$outdir"

EXCLUDES=':!graphify-out
:!components/lvgl/demos
:!components/lvgl/docs
:!components/lvgl/examples
:!components/lvgl/tests
:!components/lvgl/scripts
:!components/lvgl/env_support'

out="$outdir/qareen-$sha.tar.gz"
if [ "${SNAPSHOT_FULL:-0}" = "1" ]; then
    git archive --format=tar.gz --prefix="qareen-$sha/" -o "$out" "$rev"
    kind="everything tracked"
else
    # shellcheck disable=SC2086
    git archive --format=tar.gz --prefix="qareen-$sha/" -o "$out" "$rev" $EXCLUDES
    kind="source-only"
fi
bytes=$(wc -c < "$out")
printf 'snapshot %s\n' "$out"
printf 'commit   %s\n' "$full"
printf 'size     %s bytes\n' "$bytes"
printf 'kind     %s\n' "$kind"
