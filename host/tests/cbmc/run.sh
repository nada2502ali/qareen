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
pass=0; fail=0; skipped=0
PROOF_TIMEOUT=${PROOF_TIMEOUT:-600}   # seconds per proof; override in the environment

proof() {   # name, expected (ok|fail), command...
    name=$1; want=$2; shift 2
    # A proof that hangs must fail with its own name. Without a bound it held a runner for the platform's six hours,
    # twelve of them held the queue at once, and "still running" read the same as "never finished".
    # The clock is printed with every proof, because a timeout is set from a measurement and this is the
    # only place the proofs run. A number chosen from a wish is the same defect as a bound chosen from a
    # wish, and the timeout that hid fill_proof behind "TIMED OUT after 600s" had no measurement behind it.
    t0=$(date +%s)
    rc=0; out=$(timeout "$PROOF_TIMEOUT" "$@" 2>&1) || rc=$?
    t1=$(date +%s); took=$((t1 - t0))
    if [ "$rc" -eq 124 ]; then
        fail=$((fail + 1)); printf 'cbmc %-16s TIMED OUT after %ss, not proved and not refuted\n' "$name" "$PROOF_TIMEOUT"
        return 0
    fi
    if [ "$rc" -eq 0 ]; then got=ok; else got=fail; fi
    if [ "$got" = "$want" ]; then
        pass=$((pass + 1)); printf 'cbmc %-16s %s (as expected) in %ss\n' "$name" "$got" "$took"
    else
        fail=$((fail + 1)); printf 'cbmc %-16s %s, expected %s, in %ss\n' "$name" "$got" "$want" "$took"
        echo "$out" | grep -E "FAILURE|PARSING ERROR|error:" | head -5
    fi
}

proof gate_proof     ok   cbmc gate_proof.c -I"$CORE" --function main --unwind "$UNWIND" --unwinding-assertions
proof gate_symbolic  ok   cbmc gate_symbolic.c -I"$CORE" --function main --unwind 64 --unwinding-assertions
proof gate_per_effect ok  cbmc gate_per_effect.c -I"$CORE" --function main --unwind 64 --unwinding-assertions
proof radio          ok   cbmc radio.c -I"$CORE" --function main --unwinding-assertions
# Q353 closed: the authority input has to be exercised, not assumed. This proof offers the wrong authority
# over every effect in the table and requires the refusal, and requires that an accepted authority
# on an unclaimed effect can still allow - so it cannot be satisfied by a gate that refuses all.
proof authority      ok   cbmc authority.c -I"$CORE" --function main --unwinding-assertions
# 64 covers two loops: the claim table (30 rows) and the vsnprintf the install path formats through. Both
# assert their own bound, so if either grows past it this fails loudly with an unwinding assertion rather
# than passing on a truncated path. The stub for hb_token_verify writes a token the device could be handed
# and hb_time_unix returns a real instant - before that, the OK branch explored a token no verifier can
# produce and a clock no device can have, which is how this proof came to report a colour it had not earned.
#
# --unwind 96 here, not 64: the flag below stops the static objects being zeroed, so the install path formats
# longer lines and CBMC's vsnprintf model needs more iterations. Measured, not picked - 64 fails the unwinding
# assertion, 96 verifies, and the assertion itself is what makes a bound too small loud rather than silent.
#
# --nondet-static is load-bearing and its absence is why F1a read green for a week. CBMC zero-initializes
# objects with static storage, so the stub's `g_verify` was the constant HB_TOKEN_OK, and the F1a block's
# `__CPROVER_assume(g_verify != HB_TOKEN_OK)` had no satisfying path: every assertion in the refusal branch
# was vacuously true. Deleting the refusal, writing s_scope.token_installed inside the refusal, and writing
# it at function entry all stayed green. With this flag the block is reachable and all three plants fail.
# Q802: fill_proof is a pre-release proof, not a CI proof, and the number says why. With the ceiling raised
# to 3600s the cbmc job was still running it when the job hit its own 45-minute limit, so it did not finish
# in forty-five minutes on a runner - a proof nobody can wait for is a proof nobody runs. PROOF_SLOW=1 runs
# it. The line below is printed either way, so a green set never quietly means eight proofs when seven ran.
if [ "${PROOF_SLOW:-0}" = 1 ]; then
    proof fill_proof     ok   cbmc fill/fill_proof.c "$CORE/hb_gate.c" fill/stubs.c -I"$CORE" -Ifill/stub -I"$IFACES" -I"$BOARDS" -DHB_HOST_BUILD --function main --unwind 96 --unwinding-assertions --nondet-static
else
    skipped=$((skipped + 1))
    printf 'cbmc %-16s NOT RUN here - a pre-release proof (Q802): it did not finish in 45 minutes on a runner; PROOF_SLOW=1 runs it\n' fill_proof
fi
proof gate_tip       ok   cbmc fill/gate_tip.c -I"$CORE" --function main --unwind 64 --unwinding-assertions
# Inverted on purpose: Q96 is open, so W3 must still find the counterexample. The day it stops is news.
proof w3_counterexample fail cbmc fill/w3.c "$CORE/hb_gate.c" fill/stubs.c -I"$CORE" -Ifill/stub -I"$IFACES" -I"$BOARDS" -DHB_HOST_BUILD --function main --unwind 4 --unwinding-assertions

echo "cbmc: $pass of $((pass + fail)) proofs in the expected direction ($CLAIMS claims, unwind $UNWIND)"
if [ "$skipped" -gt 0 ]; then
    echo "cbmc: $skipped proof(s) not run here - named above, a pre-release proof and not a pass"
fi
[ "$fail" -eq 0 ]
