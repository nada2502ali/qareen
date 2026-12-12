#!/usr/bin/env bash
# Run each target and report all of them, instead of the first failure hiding the rest.
#
# The host step used to be one `&&` chain: `make tests && make lifecycle && make pattern && make sweep && make applayer`.
# A failure in the first target cancelled four readings that had already been paid for - which is why a red run kept
# arriving with one failing step and no gate named, and why the CBMC step after it was skipped. Every target runs here,
# each result is recorded, and the step fails if any of them did.
#
#   bash .github/ci/each.sh tests lifecycle pattern sweep applayer
set -u
rc_all=0
ran=(); failed=(); 
for t in "$@"; do
  echo "::group::make $t"
  bash .github/ci/step.sh "target-$t" "cd host/render && make $t"
  rc=$?
  ran+=("$t")
  if [ $rc -ne 0 ]; then failed+=("$t"); rc_all=1; fi
  echo "::endgroup::"
  echo "each: $t exited $rc"
done
echo "each: ran ${#ran[@]} target(s): ${ran[*]}"
if [ ${#failed[@]} -eq 0 ]; then
  echo "each: every target passed"
else
  echo "each: FAILED - ${#failed[@]} of ${#ran[@]} failed: ${failed[*]}"
fi
exit $rc_all
