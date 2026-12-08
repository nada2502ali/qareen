#!/bin/sh
# The CBMC proofs, as a gate that can be run locally and that cannot go stale.
#
# Three things were wrong with the way gates.yml ran these, and all three made the gate unable to pass:
#   - `cd host/tests/cbmc` then `-I../../components/qareen/src/core` resolves to host/components. It is
#     three levels up, not two, so five proofs failed to find hb_gate.h at all.
#   - the fill_proof step compiles hb_gate.c, which includes hb_hal.h, and never put interfaces/ on the
#     include path.
#   - gate_proof's --unwind 12 was a number picked once. The claim loop runs HB_CLAIM_COUNT times, and
#     the table has grown past 12, so the unwinding assertion failed. The bound is derived from the
#     table here, so it cannot go stale again: add a claim, the bound grows with it.
#
# Usage: host/tests/cbmc/run.sh            (cbmc must be on PATH)
set -e
cd "$(dirname "$0")"
ROOT=../../..
CORE=$ROOT/components/qareen/src/core
IFACES=$ROOT/components/qareen/interfaces
BOARDS=$ROOT/components/qareen/boards
CLAIMS=$(grep -c 'X("C' "$CORE/hb_claims.h")
UNWIND=$((CLAIMS + 2))
pass=0; fail=0

proof() {   # name, expected (ok|fail), command...
    name=$1; want=$2; shift 2
    if out=$("$@" 2>&1); then got=ok; else got=fail; fi
    if [ "$got" = "$want" ]; then
        pass=$((pass + 1)); printf 'cbmc %-16s %s (as expected)\n' "$name" "$got"
    else
        fail=$((fail + 1)); printf 'cbmc %-16s %s, expected %s\n' "$name" "$got" "$want"
        echo "$out" | grep -E "FAILURE|PARSING ERROR|error:" | head -5
    fi
}

proof gate_proof     ok   cbmc gate_proof.c -I"$CORE" --function main --unwind "$UNWIND" --unwinding-assertions
proof gate_symbolic  ok   cbmc gate_symbolic.c -I"$CORE" --function main --unwind 64 --unwinding-assertions
proof gate_per_effect ok  cbmc gate_per_effect.c -I"$CORE" --function main --unwind 64 --unwinding-assertions
proof radio          ok   cbmc radio.c -I"$CORE" --function main --unwinding-assertions
proof fill_proof     ok   cbmc fill/fill_proof.c "$CORE/hb_gate.c" fill/stubs.c -I"$CORE" -Ifill/stub -I"$IFACES" -I"$BOARDS" -DHB_HOST_BUILD --function main --unwind 4 --unwinding-assertions
proof gate_tip       ok   cbmc fill/gate_tip.c -I"$CORE" --function main --unwind 64 --unwinding-assertions
# Inverted on purpose: Q96 is open, so W3 must still find the counterexample. The day it stops is news.
proof w3_counterexample fail cbmc fill/w3.c "$CORE/hb_gate.c" fill/stubs.c -I"$CORE" -Ifill/stub -I"$IFACES" -I"$BOARDS" -DHB_HOST_BUILD --function main --unwind 4 --unwinding-assertions

echo "cbmc: $pass of $((pass + fail)) proofs in the expected direction ($CLAIMS claims, unwind $UNWIND)"
[ "$fail" -eq 0 ]
