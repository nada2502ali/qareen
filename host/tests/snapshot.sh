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

# demos and examples are NOT excluded: lvgl's esp.cmake registers both as include directories unconditionally, so a
# tree without them fails configure with "Include directory ... is not a directory".
# env_support is NOT excluded: components/lvgl/CMakeLists.txt includes env_support/cmake/esp.cmake, so an archive
# without it cannot configure at all. It was excluded as "vendored support files" and it is the one vendored path the
# build reads (Q-snapshot). Documentation, tests and scripts stay out: nothing reads them.
EXCLUDES=':!graphify-out
:!components/lvgl/docs
:!components/lvgl/tests
:!components/lvgl/scripts'

out="$outdir/qareen-$sha.tar.gz"
# The archive names itself. A copy with no .git answers to whatever the reader calls it - one archive was
# quoted as 76bd3e4, as 067896e and as a181b0 in three places at once, and nothing inside it could settle
# which tree it was. COMMIT sits at the root, outside the prefix, so `tar -xzOf archive COMMIT` answers.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
printf '%s\n' "$full" > "$tmp/COMMIT"
mkdir -p "$tmp/qareen-$sha"
printf '%s\n' "$full" > "$tmp/qareen-$sha/COMMIT"
if [ "${SNAPSHOT_FULL:-0}" = "1" ]; then
    git archive --format=tar --prefix="qareen-$sha/" -o "$tmp/base.tar" "$rev"
    kind="everything tracked"
else
    # shellcheck disable=SC2086
    git archive --format=tar --prefix="qareen-$sha/" -o "$tmp/base.tar" "$rev" $EXCLUDES
    kind="source-only"
fi
tar -rf "$tmp/base.tar" -C "$tmp" COMMIT
# Twice on purpose: at the root for a reader who lists the archive, and inside the prefix for the first thing
# anyone does in an extracted copy, which is `cat COMMIT` from the directory they are standing in.
tar -rf "$tmp/base.tar" -C "$tmp" "qareen-$sha/COMMIT"
gzip -9 -c "$tmp/base.tar" > "$out"
bytes=$(wc -c < "$out")
printf 'snapshot %s\n' "$out"
printf 'commit   %s\n' "$full"
printf 'size     %s bytes\n' "$bytes"
printf 'kind     %s\n' "$kind"
