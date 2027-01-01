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
    # The runner reads a capability it does not have from the exact words "NOT RUN", and this line said "did not run"
    # instead: on 2027-01-02 a push through host/tests/push.sh was refused with "1 failed: cbmc" on a box whose set reads
    # the same absence as UNRUN, so the door was red for a tool the runner would not call missing. The token is the
    # runner's, not this script's, and the words after it are the reason a person reads. CI installs cbmc, so the same
    # line there is FAILED by run.py's rule - a gate that cannot check the one thing it exists to check is never quiet.
    echo "NOT RUN: cbmc: there is no cbmc on PATH, so the proofs did not run and check_cbmc.py only counts harnesses - a set that reads this as UNRUN has not proved anything"
    exit 2
fi
sh host/tests/cbmc/run.sh
