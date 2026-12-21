# qareen-station

The host tool for a Qareen device: it holds the keys, provisions a unit, takes
checkpoints of a case and keeps the ledger, and turns a case into a package a
third party can verify. It is a separate codebase from the firmware and does not
build, link or modify anything in it.

Status: slices 1 to 4, reviewed on 2026-12-21 and fixed against the review. `verify`
runs over a case directory, a `.qcase` bundle or a package, and reports every check
including the ones it could not run and why. `checkpoint` countersigns a case into a
hash-chained ledger, which is what catches a case rolled back to an older consistent
state where the device cannot see it. `provision`, `device-cert`, `revoke` and
`revocations export` are the identity half. See `docs/VERIFY.md` for the algorithm,
the exact bytes, the receipt and ledger formats and test vectors, `docs/BUNDLE.md`
for the export bundle, `docs/PROVISIONING.md` for the certificate, the provisioning
record and revocation, and `docs/VERIFIER.md` for the person on the other side of a
case.

## Use

    python3 -m qareen_station keygen --out keys/                   # the station key
    python3 -m qareen_station fixture /tmp/case --records 5         # a case to test with
    python3 -m qareen_station verify /path/to/case-root             # a case directory
    python3 -m qareen_station verify case.qcase                     # a device's export
    python3 -m qareen_station checkpoint /path --key keys/station.key.pem \
        --ledger ledger.jsonl --pub keys/station.pub.pem            # countersign a case
    python3 -m qareen_station ledger verify --ledger ledger.jsonl \
        --pub keys/station.pub.pem                                  # check the chain
    python3 -m qareen_station ledger list --ledger ledger.jsonl
    python3 -m qareen_station provision --new-challenge ch.bin      # a provisioning ceremony
    python3 -m qareen_station device-cert --record rec.json --key keys/station.key.pem \
        --out cert.json                                             # the certificate a verifier holds
    python3 -m qareen_station revoke --serial QR-0A1B2C --at-unix 1767224000 \
        --key keys/station.key.pem --ledger ledger.jsonl            # revoke from a date
    python3 -m qareen_station revocations export --ledger ledger.jsonl \
        --key keys/station.key.pem --out revocations.json           # the signed list
    python3 -m qareen_station package case.qcase --ledger L --pub keys/station.pub.pem \
        --out case.qpkg
    python3 -m qareen_station verify case.qpkg --expect-fingerprint <64 hex>
    python3 -m qareen_station device-keygen --out dev/              # a fixture checkpoint key
    python3 tests/run_tests.py

`verify` alone needs nothing beyond the Python standard library, which is
deliberate: a verifier a third party cannot run is not a verifier. `keygen` and
`checkpoint` need `cryptography`.

## The suite's number, and what it depends on

    python3 tests/run_tests.py                               # 149 passed, 0 failed, 2 skipped
    QAREEN_FW_SRC=/path/to/qareen python3 tests/run_tests.py # 161 passed, 0 failed

Measured on 2026-12-21, three ways:

| what is on the machine | result |
| --- | --- |
| `QAREEN_FW_SRC` naming a firmware checkout | 161 passed, 0 failed, nothing skipped |
| no variable, a firmware checkout at the default path `/tmp/q/qareen` | 150 passed, 0 failed, 1 skipped (`ckpt_xcheck.c`) |
| no firmware checkout anywhere | 149 passed, 0 failed, 2 skipped |

Quote 161 only with a firmware checkout named. Without one the suite prints 149 or 150
depending on whether a checkout happens to sit at `/tmp/q/qareen`: `tests/chain_xcheck.c`
tries that path when the variable is unset, while `tests/ckpt_xcheck.c` reads only the
variable, so 150 is the number for a machine that has both. A number that depends on a
path nobody set is not one a reader can reproduce, which is why all three are here.

The two cross-checks compile the firmware's own code out of that checkout - `hb_ckpt.c`
for the first and `components/qareen/src/core/hb_chain.c` for the second - and feed it
the same records the Python side hashes, so they can say the station and the firmware
agree rather than that the station agrees with itself. A copy of that code in this
directory would be a second owner of the rule the cross-check exists to compare against,
which is why the test skips rather than the code being duplicated.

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
    qareen_station/bundle.py     the QEXP v2 export bundle, and its refusals
    qareen_station/package.py    the one file a stranger verifies, and the fingerprint rule
    qareen_station/qrck1.py      the firmware's QRCK v1 checkpoint, read and written
    qareen_station/identity.py   the provisioning record, the certificate, revocation
    qareen_station/cli.py        the eleven commands
    tests/run_tests.py           a valid case passes, and every way a case can be
                                 wrong is caught by the check that names it
    tests/ckpt_xcheck.c          compiles the firmware's own hb_ckpt.c and compares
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
| Revocation | implemented as a signed record and a signed list: `revoke` signs the entry when it is written, `revocations export` verifies the ledger before it signs a list, and C19 separates records before a revocation from records after it. |

So it is three of five, and the two missing are the two the original README put
first: token signing and key custody. A station that does not sign tokens is not
yet the thing the device's authorisation model assumes exists.

The status line says slices 1 to 4: it said 1 to 3 when the code was written and was
corrected at review, because a status line a reader meets before the table is not a
place to leave a stale claim.

The original text of this README, which described an empty reserved directory, is in
this repository's history on `main`.
