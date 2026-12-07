#!/bin/bash
# One definition of what the archive leaves out, used by both the auditor's tarball and the
# graph's input (Q195): two places that have to agree, written once.
set -euo pipefail
OUT=${1:?usage: make-archive.sh <out.tar.gz> [rev]}
REV=${2:-HEAD}
ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$ROOT"
git archive --format=tar.gz --prefix=qareen/ -o "$OUT" "$REV" -- . \
    ':!managed_components' ':!components/lvgl' ':!host/vendor' ':!graphify-out'
echo "archive: $OUT ($(du -h "$OUT" | cut -f1)) at $(git rev-parse --short "$REV")"
