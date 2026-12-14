#!/bin/sh
# The seal, mechanically (Q849). Regenerates the three files the register is made of, and is all or nothing: if any
# generator fails, every file is put back exactly as it was and this exits non-zero. A seal that leaves the first two
# written and the third failing is the half-written seal that slipped twice on 2026-12-14.
#
# It is not a check yet. The half that refuses a commit whose seal files are not a fresh regeneration is the next step,
# and it reads the same three files.
set -eu
AUDIT=$(cd "$(dirname "$0")/../../docs/AUDIT" && pwd)
BAK=$(mktemp -d)
trap 'rm -rf "$BAK"' EXIT
for f in REGISTER.md ../../docs/REGISTER.md; do :; done
FILES="register-open.txt verdicts.txt MANIFEST.txt"
cp "$AUDIT"/register-open.txt "$AUDIT"/verdicts.txt "$AUDIT"/MANIFEST.txt "$BAK"/
cp "$AUDIT"/../REGISTER.md "$BAK"/REGISTER.md
restore() {
    for f in $FILES; do cp "$BAK/$f" "$AUDIT/$f"; done
    cp "$BAK/REGISTER.md" "$AUDIT/../REGISTER.md"
}
fail=0
for g in gen_register gen_verdicts gen_manifest; do
    if ! (cd "$AUDIT" && python3 "$g.py" >/dev/null 2>"$BAK/$g.err"); then
        echo "seal: $g failed: $(head -1 "$BAK/$g.err")" >&2
        fail=1
        break
    fi
done
if [ "$fail" -ne 0 ]; then
    restore
    echo "seal: nothing was written - all four files are as they were" >&2
    exit 1
fi
echo "seal: register-open.txt, verdicts.txt, MANIFEST.txt and REGISTER.md regenerated from the rows"
