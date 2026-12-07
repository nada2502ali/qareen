# Test fixtures only

The two key pairs in this directory are test keys for the host crypto suite
(`host/tests/test_crypto.c`). They exist so the suite can sign a manifest and an
evidence head and then prove that a tampered one fails.

- `manifest-signing.*` signs the update manifest in the tests (ECDSA P-256).
- `evidence-signing.*` signs the evidence head in the tests (RSA-PSS 3072).

They are not device keys, they are not provisioned anywhere, and they must never
be copied onto a device. The device-side public keys are separate and are
compiled in or provisioned per unit (file 06). Treat anything signed with these
keys as worthless: the private halves are in the repository on purpose so the
suite can run offline.
