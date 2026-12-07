# The provisioning station

This directory is reserved for the station, which is the machine that holds the key and
signs things the device can only verify. It is empty on purpose: there is no code here
yet, and a skeleton that looks runnable would be worse than an empty directory that says
what it is for.

## Why the station exists at all

The device must never be able to mint its own authorisation. The signed scope token is
verified in the firmware (`components/qareen/src/core/hb_token.c`) and signed here, so a
token that a device accepted is evidence that someone off the device approved that job.
The same rule covers the evidence head: a device that signs its own evidence can forge it.

Design and wire format: `docs/AUTH/scope-token.md`.
Key lifecycle and provisioning stages: `docs/RESEARCH/06-key-provisioning-lifecycle.md`.

## What it will hold, when it is built

- **Token signing.** Mint a token for a named operator, scope, case, effect set and
  window, sign it with the station's key, and hand back the bytes the device installs.
- **Key custody.** The signing key never leaves the station's protection (the decided path
  is the DS peripheral on the device side; the station's counterpart is not chosen yet).
- **Provisioning records.** The record written before a unit leaves the station, with its
  serial and public key fingerprint, so a physical device can be matched to a row.
- **Evidence verification.** Checking a device's evidence chain against the key it claims.
- **Revocation.** The list the device would need to refuse a token early, and the path
  that delivers it. Neither exists yet.

## What it is not

Not a server the device phones home to: the device verifies offline and refuses without a
token. Not part of the firmware build. Not a place to keep a key in a file next to the
code, which is the failure mode the whole design exists to avoid.

## Status

Nothing here is implemented. No end-to-end signed token has been produced anywhere in this
repository, and the host token vectors use a 32-bit hash as a stand-in for the signature,
which `host/tests/test_token.c` says in its header.
