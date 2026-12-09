#!/bin/bash
# One definition of what the archive leaves out, used by both the auditor's tarball and the
# graph's input (Q195): two places that have to agree, written once.
set -euo pipefail
OUT=${1:?usage: make-archive.sh <out.tar.gz|out.tar.xz> [rev]}
# The format follows the name, and a name that says neither is refused. It did not: the script wrote gzip and the
# caller named the file .tar.xz, so a reader with xz got "not in xz format" and the archive that arrived was a
# different container from the one its name promised. A name is a claim about the bytes.
case "$OUT" in
  *.tar.xz) FMT=tar.xz ;;
  *.tar.gz|*.tgz) FMT=tar.gz ;;
  *) echo "archive: refused - $OUT ends in neither .tar.gz nor .tar.xz, and this script will not write one format under another's name"; exit 1 ;;
esac
REV=${2:-HEAD}
ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
cd "$ROOT"
git archive --format=$FMT --prefix=qareen/ -o "$OUT" "$REV" -- . \
    ':!managed_components' ':!components/lvgl' ':!host/vendor' ':!graphify-out'
echo "archive: $OUT ($(du -h "$OUT" | cut -f1)) at $(git rev-parse --short "$REV")"
