# Verifying a Qareen evidence case

This is the algorithm, the exact bytes, and test vectors. It is written so that
someone who has never seen the firmware can check a case with their own code and
compare answers with the reference implementation in this package.

Slices 1 and 2 verify a case directory, and countersign it. What is not built yet:
the device's own checkpoint signature (needs the device key, S4), packages (S3) and
revocation (S4). The report names every check that had nothing to run against.

## What a pass means, and what it does not

A pass means the records on the card are the records the device recorded: every
artifact is the artifact its record names, the records link to each other in the
order the index states, and the head the chain produces is the head the device
saved.

A pass does not mean the records are true. The chain is a hash chain. Anyone who
can write every file in the case directory can rewrite the whole set consistently
and it will still pass. What turns consistency into authenticity is a signature by
a key the writer does not hold, and that is the device checkpoint (C14 to C16) and
the station receipt (C17 to C19), neither of which exists in the input slice 1
verifies.

A pass also does not mean the case is complete. The record count in `chain.json`
is not signed, so an older head with its older index and its older artifacts is a
consistent case that is simply shorter. The device keeps a count in NVS that
catches a card-only rollback; a third party has nothing on the card that catches
it, and needs the station's ledger for that (C18).

With a receipt in the input, a pass means more: the station signed this exact
case, at this length, with this head, and nothing it signed before says the case
was ever longer or different. That is the only thing in this design that catches a
case and its settings restored together, because every value the device reads is
restored with it.

## Where the case lives on the device

The storage is an internal wear-levelled FAT partition (`partitions.csv`, the
`storage` entry; `hb_hal_storage.c` mounts it with
`esp_vfs_fat_spiflash_mount_rw_wl`), not a removable card, so the case leaves the
device only through the device's own export. The layout is:

    <root>/cases/<case>/case.json          who the case is, and the versions that wrote it
    <root>/cases/<case>/index.jsonl        one line per record, in chain order
    <root>/cases/<case>/captures/<name>    the artifacts
    <root>/cases/<case>/metadata/<name>.json   the chained records (note: the name already
                                               ends in .json, so the file is <name>.json.json)
    <root>/cases/<case>/chain.sig          device checkpoint, when one exists
    <root>/chain/<case>.json               the chain state: {"count":N,"head":"<64 hex>"}
    <root>/cases/<case>/chain.json         the chain state in the pre-Q207 layout

`hb_evidence.c` reads the state from `<root>/chain/` first and falls back to the
copy inside the case directory, which it treats as a weaker layout because a
rollback that removes the case directory removes the state with it. The station
reports that fallback as a warning (C09), not a failure.

## The exact bytes

Every line below is what `hb_evidence.c` writes with `fprintf`, so the bytes are
the bytes:

    case.json
    {"case":"%s","name":"%s","rules":"%s","parser":"%s","fw":"%s","anchor":"none"}\n

    metadata record (this is what the chain hashes, trailing newline included)
    {"file":"%s","bytes":%u,"sha256":"%s","source":"%s","assessment":"%s",
     "time_unix":%ld,"time_source":"%s","monotonic_ms":%llu,"anchor":"none",
     "rules":"%s","parser":"%s","fw":"%s"}\n

    index line
    {"file":"%s","sha256":"%s","n":%u,"ms":%lu,"rules":"%s","parser":"%s"}\n

    chain state
    {"count":%u,"head":"%s"}\n

The artifact's name is `<stem>-<first 16 hex of its SHA-256>.json`, where the stem
is the caller's file name up to its first `.`, at most 16 characters. The name is
a fact about the bytes, so identical bytes cannot land on two names and different
bytes cannot share one.

A record is at most 511 bytes: the writer refuses a record that would not fit
`HB_CHAIN_RECORD_MAX` (512) before it writes anything. The index line is not
hashed, and its `n` and `ms` fields are the writer's own claims; `n` must equal
the record's position and `ms` is the monotonic clock in milliseconds, which
resets on every boot and must not be used for ordering. Ordering comes from the
counter inside the chain.

## The chain

    h_0 = 32 zero bytes
    h_n = SHA-256(h_{n-1} || LE32(n) || metadata_record_bytes)

The counter is 1-based and little endian, and it is inside the hash, so a record
cannot be moved to a different position without breaking every later link.

## Test vectors

A three-record case built by `qareen_station.fixtures.build_case` with the default
payloads `record 1\n`, `record 2\n`, `record 3\n` and `time_source` `sntp`. Record
1, exactly 302 bytes:

    {"file":"rec1-b6c34d7341759ea0.json","bytes":9,"sha256":"b6c34d7341759ea07aa0fa1ca51ba7387534aef2c181feab657b9c9ea443ef4a","source":"fixture","assessment":"ASM-0001","time_unix":1767225660,"time_source":"sntp","monotonic_ms":1000,"anchor":"none","rules":"rules-1","parser":"parser-1","fw":"0.4.0-dev"}

Heads, after each record:

| n | h_n |
| --- | --- |
| 0 | `0000000000000000000000000000000000000000000000000000000000000000` |
| 1 | `1a82432d43ccd50ee77816d679359b4986c8c92544f2c6d444a0d71d22137c35` |
| 2 | `049441905b658347f1100224ec07d98c6c081e280da502d6e0f6bc3729eac5ba` |
| 3 | `000d04c8445ec8d2591925ae6ed5d7bb7a72f9081c03a28105d9c6536ed0e3d3` |

Artifact digests for the same case: record 1
`b6c34d7341759ea07aa0fa1ca51ba7387534aef2c181feab657b9c9ea443ef4a`, record 2
`be33ad1e26800eed31e4cd2ab79991045d5756bfd1292e701709c400cf37d635`, record 3
`7fc9fde5f19feae737384e47626484431c5c9679b5d627956ee0f3b64b359231`. The
`index.jsonl` of that case hashes to
`e31cb0693f9a8340c32e29a87fbae2fac066dbf2ee5ed21ae090d015535fa27e` and its first
metadata record to
`38d51e5d90943d5409e558a384885a0cb84400dac8625773b380adb7fce57d7d`.

`tests/run_tests.py` pins the last two, so a drift in the station's own writer
fails the suite. `tests/chain_xcheck.py` (run by the same suite when a firmware
checkout is available) compiles the firmware's own `hb_chain.c` and compares its
head with this implementation over the same records.

## The receipt

A receipt is the station's statement that it saw a case at a given length with a
given head. The device's own checkpoint says which device wrote the records; the
receipt says how many records the station has seen from that device. Two
signatures, two jobs, and neither substitutes for the other.

The signed message, as canonical JSON (sorted keys, no spaces, ASCII, no trailing
newline):

    {"case":"CASE-9001","case_digest":"<64 hex>","count":4,"device":"QR-0A1B2C",
     "genesis":"<64 hex>","head":"<64 hex>","kind":"qareen-case-receipt",
     "not_run":["C01","C13","C14","C15"],"ran":["C02","C03","..."],
     "station":"<64 hex fingerprint>","strict":false,"taken_at":"2026-12-08T10:11:37Z",
     "taken_unix":1767226000,"v":2,"verdict":"PASS"}

- `genesis` is the head after the first record, so a whole-chain replacement is
  detectable and not only a tail truncation.
- `case_digest` covers the case's content (below), not the container it arrived in.
- `ran` and `not_run` record what the station actually checked before it signed.
  A receipt that hides a check it could not run is a receipt that overstates
  itself, and these two fields are what make that visible.
- `station` is the SHA-256 of the station public key's SubjectPublicKeyInfo, and it
  is the trust anchor a verifier needs out of band.

The signature is ECDSA P-256 over SHA-256 of those bytes: the same scheme and key
id (1) the device already verifies scope tokens and manifests with. The receipt
file carries the exact signed bytes beside the parsed message:

    {"alg":"ECDSA-P256-SHA256","key_fingerprint":"<64 hex>","message":{...},
     "message_b64":"<base64 of the canonical bytes>","sig_b64":"<base64 DER>"}

A verifier checks the signature over `message_b64`, then checks that
`message_b64` is the canonical encoding of `message`. A receipt edited in transit
fails the first; one re-encoded by a tool that changed key order or spacing fails
the second.

## The case digest

    for each file in canonical order:  kind NUL name NUL SHA-256(bytes)
    case_digest = SHA-256 of the concatenation

Canonical order is `case`, `index`, `chain_state`, `checkpoint`, then `metadata`
and `capture` per index line. The kind is in the digest, so a record cannot be
moved from `captures/` to `metadata/` without changing it. A missing file digests
as the literal bytes `\x00missing`, which cannot collide with a real digest.

## The ledger

Every receipt the station signs goes into a ledger, one JSON object per line:

    {"seq":1,"prev":"<64 hex>","h":"<64 hex>","receipt":{...}}

`h` is the SHA-256 of the canonical encoding of the entry with `h` removed, and
`prev` is the previous entry's `h`, with 64 zeros for the first. So the ledger is
a hash chain: a station that rewrites its own history has to rewrite every later
entry and still cannot produce a chain that verifies from a `prev` it already
published.

The ledger is what answers the question the device cannot: a case presented with
two records, when the ledger holds a receipt for twelve, is a rollback, and it
says so by number.

## The checks

Each check has an id, a verdict and, when it cannot run, the reason. The report
prints the checks that ran and the checks that did not, separately, because a
report that only lists passes cannot be told apart from one that skipped
everything.

| id | what a pass proves |
| --- | --- |
| C01 | the container is intact and its manifest matches its files: what is verified is what the station wrote (bundles and packages) |
| C02 | the case identifies itself, so a record cannot be moved between cases unnoticed |
| C03 | the record order the chain depends on is stated by the device, not inferred |
| C04 | the bytes recorded are the bytes on the card |
| C05 | the chained record and the artifact describe the same bytes |
| C06 | the records link to each other in the order the index states |
| C07 | the number of records on the card is the number the device recorded |
| C08 | the chain state is the state of these records, not of a different set |
| C09 | deleting the case directory leaves the count that says it existed (Q207) |
| C10 | nothing was placed in `captures/` outside the record (Q127) |
| C11 | the records on the card are exactly the records the chain covers |
| C12 | a record that says when it was taken is not lying about its clock |
| C13 | the label is bound to a key by a certificate, and the certificate and the case name the same device |
| C14 | the checkpoint parses as the firmware's QRCK version 1, and its head is the head the chain state holds |
| C15 | the checkpoint's signature verifies under the checkpoint key (--ckpt-pub), over bytes 0..43 |
| C16 | a whole-chain replacement is detectable, not only a tail truncation (runs with a receipt) |
| C17 | the station saw this exact case, at this length, with this head (runs with a receipt and the station key) |
| C18 | a case rolled back to an older consistent state is visible where the device cannot see it (Q212; runs with the ledger) |
| C19 | a revoked device's later records stop being accepted, by name, and its earlier ones are not disowned |
| C20 | the station key is the fingerprint the recipient holds, not a key the input chose for itself |
| C21 | the key block recorded at provisioning is present, well formed, and the one the certificate carries |

C14 runs whenever the device wrote a checkpoint. C13, C15 and C19 need the device
certificate and the revocation list (--device-cert, --revocations); without them they
report not run and why, which is not the same as passing. C01 runs whenever the input is a container
(a `.qcase` bundle or a package) and says it did not run when the input is a bare
case directory, because a directory has nothing above the files claiming to
describe them. C13 is the one worth reading: a case directory carries no device id
at all. Nothing in `case.json` and nothing in a
metadata record names the device, which is why a record cannot be bound to a
device today (Q139), and why the checkpoint and the package have to carry it.

## Running it

    python3 -m qareen_station verify /path/to/root            # a case directory
    python3 -m qareen_station verify /path --case CASE-9001   # when the root holds several
    python3 -m qareen_station verify /path --json --strict    # machine output; a check that
                                                             # could not run is a failure

    # with a receipt and the station key
    python3 -m qareen_station verify /path --ledger L --pub station.pub.pem
    python3 -m qareen_station verify /path --receipt R.json --pub station.pub.pem

    # a bundle the device exported
    python3 -m qareen_station verify case.qcase

    # a package: the fingerprint is not optional
    python3 -m qareen_station verify case.qpkg --expect-fingerprint <64 hex>

A package is refused before the run when `--expect-fingerprint` is missing. The
station key inside the package cannot vouch for itself: without the fingerprint
obtained out of band (printed by `keygen`, and the value that belongs on the
provisioning record), a package proves only that it is internally consistent,
which is what the device already proves and what is not enough. C20 is where that
comparison is recorded in the report.

A bundle that does not match the format is refused with the byte offset and the
field, for example `byte 4 (version): 1 was a pre-release format that never
shipped` or `entry 4 (rec2-....json) at bytes 812-905 does not hash to its
sha256`. The reader does not accept a near miss, and does not fall back to what a
device happened to write: if a real bundle arrives and does not match, the bundle
is wrong and the firmware is what gets fixed.

    # the station side
    python3 -m qareen_station keygen --out ./keys
    python3 -m qareen_station checkpoint /path --key keys/station.key.pem \
        --ledger ledger.jsonl --pub keys/station.pub.pem --device QR-0A1B2C
    python3 -m qareen_station ledger verify --ledger ledger.jsonl --pub keys/station.pub.pem
    python3 -m qareen_station ledger list --ledger ledger.jsonl

The passphrase comes from `QAREEN_STATION_PASSPHRASE` or `--passphrase-file`, never
from the command line, where it would sit in the process list.

Exit status is 0 when no check failed, 1 when one did, so it can gate a script.
