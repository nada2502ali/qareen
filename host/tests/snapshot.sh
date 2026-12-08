#!/bin/sh
# Produce a source-only snapshot of a commit, for anyone who measures the tree without git.
#
# Why: the audit's copies are extracted archives with no .git and no remote, so it cannot pull. A snapshot
# made by `git archive` contains exactly the tracked files of the commit - no build output, no objects, no test
# artefacts, because untracked and ignored paths are never in the index - and it extracts without credentials.
#
# Usage:
#   sh host/tests/snapshot.sh                 # HEAD, written to ./qareen-<sha>.tar.gz
#   sh host/tests/snapshot.sh <rev> <outdir>  # any commit, into a directory
#
# It prints the archive path, its size and the commit it was made from, on one line each, so a report can quote
# them without guessing.
set -e
cd "$(dirname "$0")/../.."
rev=${1:-HEAD}
outdir=${2:-.}
sha=$(git rev-parse --short "$rev")
full=$(git rev-parse "$rev")
mkdir -p "$outdir"
out="$outdir/qareen-$sha.tar.gz"
git archive --format=tar.gz --prefix="qareen-$sha/" -o "$out" "$rev"
bytes=$(wc -c < "$out")
printf 'snapshot %s\n' "$out"
printf 'commit   %s\n' "$full"
printf 'size     %s bytes\n' "$bytes"
