# qareen-station

The host tool for a Qareen device: it holds the keys, provisions a unit, takes
checkpoints of a case and keeps the ledger, and turns a case into a package a
third party can verify. It is a separate codebase from the firmware and does not
build, link or modify anything in it.

Status: slices 1, 2 and 3. `verify` runs over a case directory and reports every
check, including the ones it could not run and why. `checkpoint` countersigns a
case into a hash-chained ledger, which is what catches a case rolled back to an
older consistent state where the device cannot see it. The device's own signature
(C14, C15) needs the device key and is S4; packages are S3; revocation is S4. See
`docs/VERIFY.md` for the algorithm, the exact bytes, the receipt and ledger
formats, and test vectors, and `docs/BUNDLE.md` for the export bundle.

## Use

    python3 -m qareen_station verify /path/to/case-root
    python3 -m qareen_station fixture /tmp/case --records 5
    python3 -m qareen_station verify case.qcase                     # a device's export
    python3 -m qareen_station package case.qcase --ledger L --pub station.pub.pem \
        --out case.qpkg
    python3 -m qareen_station verify case.qpkg --expect-fingerprint <64 hex>
    python3 tests/run_tests.py

`verify` alone needs nothing beyond the Python standard library, which is
deliberate: a verifier a third party cannot run is not a verifier. `keygen` and
`checkpoint` need `cryptography`.

## The suite's number, and what it depends on

    python3 tests/run_tests.py                               # 127 passed, 1 skipped
    QAREEN_FW_SRC=/path/to/qareen python3 tests/run_tests.py # 128 passed, 0 skipped

128 is the number to quote only with a firmware checkout named. Without one the
suite prints 127 and one skip, and the skip is `tests/chain_xcheck.c`: it compiles
`components/qareen/src/core/hb_chain.c` out of that checkout and feeds it the same
records the Python side hashes, so it can say the station and the firmware agree on
a head rather than that the station agrees with itself. A copy of the chain code in
this directory would be a second owner of the rule the cross-check exists to compare
against, which is why the test is skipped rather than the code duplicated. The default
path is `/tmp/q/qareen`; set `QAREEN_FW_SRC` to wherever the tree is.

## Layout

    qareen_station/caseread.py   read the case as the device wrote it
    qareen_station/canon.py      canonical bytes: what is signed, and the case digest
    qareen_station/keys.py       the station key: ECDSA P-256, encrypted at rest
    qareen_station/receipt.py    the signed statement, and its checks
    qareen_station/ledger.py     the hash-chained ledger of every receipt
    qareen_station/chain.py      the hash chain, as hb_chain.c computes it
    qareen_station/checks.py     the checks, one verdict each
    qareen_station/report.py     the report a person reads and the one a machine reads
    qareen_station/fixtures.py   build a case in the device's layout, for testing
    qareen_station/cli.py        verify, fixture
    tests/run_tests.py           a valid case passes, and every way a case can be
                                 wrong is caught by the check that names it
    tests/chain_xcheck.c         compiles the firmware's own hb_chain.c and compares
    docs/VERIFY.md               the spec, the bytes, the vectors, the checks
    docs/BUNDLE.md               the export bundle and the firmware change it needs

## What it will hold

Token signing (a scope token is verified on the device and signed nowhere today),
key custody, per-unit provisioning records, checkpoint receipts with a hash-chained
ledger, case packages, and revocation. Slices 2 to 5 in the plan.

## Status against this directory's README, added at reconstruction (2026-12-21)

The README that used to sit here listed five things the station holds. This is
where each one actually stands, so nobody reads the list above and assumes more:

| from the original README | state |
| --- | --- |
| Token signing (mint and sign a scope token for the device) | **not implemented.** Nothing here signs a scope token. |
| Key custody | **not implemented** as a custody mechanism: the station key is an encrypted file with a passphrase, not a hardware-protected key, and the station-side custody path is still unchosen. |
| Provisioning records | implemented: `provision`, `device-cert`, challenge and response, a record without a proven signature refused. |
| Evidence verification | implemented: `verify` over a case directory, a `.qcase` bundle or a package, twenty checks, plus `checkpoint` and the hash-chained ledger. |
| Revocation | implemented as a record and a signed list: `revoke`, `revocations export`, and the check that separates records before a revocation from records after it. |

So it is three of five, and the two missing are the two the original README put
first: token signing and key custody. A station that does not sign tokens is not
yet the thing the device's authorisation model assumes exists.

The status line further up says slices 1 to 3 because that is what it said when it
was written; the code here goes through slice 4. It was left as it was rather than
edited, because this directory is a reconstruction and the point of a
reconstruction is that it can be checked against the original.

The original text of this README, which described an empty reserved directory, is in
this repository's history on `main`.
