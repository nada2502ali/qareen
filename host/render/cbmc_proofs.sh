#!/bin/bash
# The local cbmc gate counted harnesses and asserted their bounds, and never ran one: the proofs lived only in
# CI's own job. On 2026-12-31 that showed its cost - A5 added an effect that needs a target, the authority proof's
# A3 assertion went red on the runner, and the local set read "cbmc green" on the same tree, because bookkeeping is
# not a proof. CI keeps its job; this makes the local set read the proofs too, and says so out loud when cbmc is
# absent rather than reading green on the count alone. It lives here, beside the gate, so check_gate_coverage reads
# it the same way it reads repaint_proof.sh and knows check_cbmc.py is wired.
set -u
cd "$(dirname "$0")/../.." || exit 1
python3 host/tests/check_cbmc.py || exit 1
if ! command -v cbmc >/dev/null 2>&1; then
    echo "cbmc: the proofs did not run - there is no cbmc on PATH, and check_cbmc.py only counts harnesses; exit 2 is UNRUN, not a pass"
    exit 2
fi
sh host/tests/cbmc/run.sh
