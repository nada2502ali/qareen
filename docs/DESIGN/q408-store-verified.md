# Q408 closed - prove the trust store verified, then measure the two-file ceremony

Status: plan. Nothing in this document is implemented yet.

## The row

The ceremony exists and is walkable: `token.qrt` and `trust.pem` arrive on the card, the first-use page shows the
key's fingerprint and the key id the token names, the person confirms, `hb_trust_offer` runs, `store()` sets
`HB_TRUST_TRUSTED`, and `hb_crypto_keys()` returns the key from the store (`hb_crypto.c:59-72`). What no machine can
show is that the store is what verified.

`hb_crypto_keys()` appends the host build's development key unconditionally:

```
#ifdef HB_HOST_BUILD
    static const hb_pubkey_t keys[] = { { .key_id = HB_KEY_MANIFEST_DEV, .pem = HB_KEY_MANIFEST_DEV_PEM } };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]) && n < max; i++) out[n++] = &keys[i];
#endif
```

So on the host, a token that verifies may have verified against a key compiled into the binary, and a suite that
signs with the development key proves the dev key works. The device build is guarded the other way - `#error` when
`HB_KEY_MANIFEST_DEV_PEM` is defined - so the tree already believes a compiled-in key on a device is a defect; the
host build is the hole.

The second half is the ceremony itself, end to end: two files on a card, one confirmation, a trusted store, and a
gated effect that the token authorises. Nothing measures that path today.

## The plan

1. **A build that has only the store.** The dev key is compiled in only when the build does not define
   `HB_KEY_STORE_ONLY`. A new host suite (`test_trust_store.c`) is built with that define, so in that binary the
   only key that can exist is the store's. Nothing else in the tree changes behaviour: the render harness and the
   other suites keep the dev key, because the frames they draw are not claims about verification.

2. **Two directions in that suite.** A token signed by the store's key verifies. A token signed by the development
   key is refused with the same refusal an unknown key gets - in a binary where the dev key does not exist, that is
   the proof the store was the thing that verified, rather than a key that happened to be in the build.

3. **The ceremony, measured.** The suite writes `inbox/token.qrt` and `inbox/trust.pem` into a card directory of its
   own, drives `hb_trust_offer` and the confirmation, asserts the state reaches `HB_TRUST_TRUSTED`, asserts
   `hb_crypto_keys()` now answers with the store's key id, and then runs one gated effect through the token to show
   the authority the ceremony granted is the authority the gate uses.

4. **The clock question, kept out of the proof.** A token that reads a wall clock needs SNTP (`hb_token.c:148-152`),
   and the harness has no network. The ceremony test uses a `monotonic_only` token, and the suite says so in its
   output, rather than injecting a fake SNTP answer and calling the result a measurement of the clock path.

## What this does not prove

The store's key came from a PEM the suite wrote. Whether a key provisioned by the station, on a board, through the
real card path, verifies there is still a question for hardware - the same sentence every trust row in the register
already carries.

## Cost to reverse

Low. The flag adds one branch to one function and one define to one suite's recipe; removing it returns the host
build to the dev key.
