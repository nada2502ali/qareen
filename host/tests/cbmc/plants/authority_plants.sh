#!/bin/sh
# Plant harness for the authority proof (Q353 closed): the proof has to fail when the check it measures is weakened.
#
# It never writes into the tree it measures. Each plant is applied to a copy of hb_gate.h in a temporary
# directory, and that directory goes first on the include path, so authority.c's `#include "hb_gate.h"`
# resolves to the copy and the real header is only ever read.
#
# Why this exists: the authority input was accepted on a comment and a green suite. Every host fixture now
# carries a valid scope token, so a check that never runs and a check that runs correctly look identical from
# the outside. Three plants - deleting the check, weakening it to only the empty case, and moving it ahead of
# the register - each have to turn the proof red, or the proof is measuring nothing.
#
# Usage: host/tests/cbmc/plants/authority_plants.sh   (cbmc on PATH; exits non-zero if any plant passes)
set -e
cd "$(dirname "$0")"
ROOT=../../../..
CORE=$ROOT/components/qareen/src/core
CBMC_DIR=$ROOT/host/tests/cbmc

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# $1 = name, $2 = expected (ok|fail). Runs cbmc against the copy of hb_gate.h first on the include path.
run() {
    name=$1; want=$2
    # Q805: bounded, like the fill plants. An unbounded cbmc call in a plant is a runner held hostage by a proof
    # nobody asked to run, and a plant that does not finish proved nothing.
    t0=$(date +%s)
    rc=0
    rc=0
    out=$(timeout "${PROOF_TIMEOUT:-600}" cbmc "$CBMC_DIR/authority.c" -I"$tmp" -I"$CORE" -DHB_HOST_BUILD \
        --function main --unwinding-assertions 2>&1) || rc=$?
    t1=$(date +%s); took=$((t1 - t0))
    if [ "$rc" -eq 124 ]; then
        printf 'plant %-34s TIMED OUT after %ss - it proved nothing, so this is a failure\n' "$name" "${PROOF_TIMEOUT:-600}"
        exit 1
    fi
    if [ "$rc" -eq 0 ]; then got=ok; else got=fail; fi
    if [ "$got" = "$want" ]; then
        printf 'plant %-34s %s (as expected) in %ss\n' "$name" "$got" "$took"
    else
        printf 'plant %-34s %s (EXPECTED %s)\n' "$name" "$got" "$want"
        printf '%s\n' "$out" | grep -E 'FAILURE' | head -4
        exit 1
    fi
}

plant() { cp "$CORE/hb_gate.h" "$tmp/hb_gate.h"; }

# 0. Unplanted: the real header has to be green, or the plants below prove nothing.
plant
run "none (the real header)" ok

# 1. The check deleted: the authority input is ignored entirely.
plant
sed -i 's|if (accepted != 0 \&\& (accepted \& (uint32_t)in->authority) == 0) return HB_GATE_REFUSED_AUTHORITY;|(void)accepted;|' "$tmp/hb_gate.h"
run "authority check deleted" fail

# 2. Weakened to the empty case only: the wrong non-empty authority falls through to the scope.
plant
sed -i 's|if (accepted != 0 \&\& (accepted \& (uint32_t)in->authority) == 0) return HB_GATE_REFUSED_AUTHORITY;|if (accepted != 0 \&\& in->authority == HB_AUTH_NONE) return HB_GATE_REFUSED_AUTHORITY;|' "$tmp/hb_gate.h"
run "weakened to the empty authority" fail

# 3. Moved ahead of the register: a class the product refuses is reported as an authority refusal instead.
plant
python3 - "$tmp/hb_gate.h" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
block = """    {
        const uint32_t accepted = hb_gate_effect_authorities(e);
        if (accepted != 0 && (accepted & (uint32_t)in->authority) == 0) return HB_GATE_REFUSED_AUTHORITY;
    }
"""
reg = "    if (cl && cl->decision == HB_DEC_REFUSED) return HB_GATE_REFUSED_REGISTER;\n"
assert block in s and reg in s
s = s.replace(block, "", 1)
s = s.replace(reg, block + reg, 1)
open(p, "w").write(s)
PY
run "authority check moved before the register" fail

printf 'authority plants: 3 of 3 red as expected\n'
