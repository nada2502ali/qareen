#!/bin/sh
# Plant harness for fill_proof F1a: the proof has to fail when the refusal it forbids is weakened.
#
# It never writes into the tree it measures. Each plant is applied to a copy of hb_scope.c in a temporary
# directory, and that directory goes first on the include path, so fill_proof.c's `#include "hb_scope.c"`
# resolves to the copy and the real file is only ever read.
#
# Why this exists: F1a read green for a week while proving nothing. CBMC zero-initializes objects with static
# storage, so the stub's g_verify was the constant HB_TOKEN_OK, the F1a block's assumption had no satisfying
# path, and every assertion in the refusal branch was vacuously true. Three plants - deleting the refusal,
# writing s_scope.token_installed inside the refusal branch, and writing it at function entry - all stayed
# green. run.sh now passes --nondet-static, and this harness is what keeps that honest: if the flag is dropped
# again, the plants pass and this script fails.
#
# Usage: host/tests/cbmc/plants/fill_plants.sh      (cbmc on PATH; exits non-zero if any plant passes)
set -e
cd "$(dirname "$0")"
ROOT=../../../..
CORE=$ROOT/components/qareen/src/core
IFACES=$ROOT/components/qareen/interfaces
BOARDS=$ROOT/components/qareen/boards
CBMC_DIR=$ROOT/host/tests/cbmc/fill
UNWIND=96

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp "$CORE/hb_scope.c" "$tmp/hb_scope.c"

# $1 = name, $2 = expected (ok|fail). Runs cbmc with the copy of hb_scope.c first on the include path.
run() {
    name=$1; want=$2
    if out=$(cbmc "$CBMC_DIR/fill_proof.c" "$CORE/hb_gate.c" "$CBMC_DIR/stubs.c" \
        -I"$tmp" -I"$CORE" -I"$CBMC_DIR/stub" -I"$IFACES" -I"$BOARDS" \
        -DHB_HOST_BUILD --function main --unwind "$UNWIND" --unwinding-assertions --nondet-static 2>&1); then
        got=ok
    else
        got=fail
    fi
    if [ "$got" = "$want" ]; then
        printf 'plant %-34s %s (as expected)\n' "$name" "$got"
    else
        printf 'plant %-34s %s, expected %s\n' "$name" "$got" "$want"
        echo "$out" | grep -E 'FAILURE|PARSING ERROR|error:' | head -4
        failed=$((failed + 1))
    fi
}

failed=0
cp "$CORE/hb_scope.c" "$tmp/hb_scope.c"
run "unplanted tree" ok

python3 "$ROOT/host/tests/cbmc/plants/plant.py" "$tmp/hb_scope.c" drop-refusal
run "the refusal branch deleted" fail

cp "$CORE/hb_scope.c" "$tmp/hb_scope.c"
python3 "$ROOT/host/tests/cbmc/plants/plant.py" "$tmp/hb_scope.c" write-in-refusal
run "token_installed written in refusal" fail

cp "$CORE/hb_scope.c" "$tmp/hb_scope.c"
python3 "$ROOT/host/tests/cbmc/plants/plant.py" "$tmp/hb_scope.c" write-at-entry
run "token_installed written at entry" fail

if [ "$failed" -eq 0 ]; then
    echo "plants: all three plants fail F1a, so the proof observes the write it forbids"
else
    echo "plants: $failed plant(s) did not fail F1a - the proof is not observing the write"
fi
[ "$failed" -eq 0 ]
