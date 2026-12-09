# Encryption and security: what is decided, what is built, what the distance is

Written at cc64859. **Decided: eleven entries in DECISIONS and four of the twelve memory rules are enforced by the
build. Built: no sealing, no flash encryption, no secure boot and no eFuse code of any kind - the twelve rules are
half flag-enforced and half convention, and every encryption decision in DECISIONS is a design rather than code.
The first item that has to be built rather than described is the AES-GCM container in D134, because it is the only
one of them that can be built and proved on the host without burning an eFuse.**

That is the finding this study exists to state before anyone plans the rest: a report that calls artefacts sealed, a
device provisioned, or the memory rules held is describing a decision or a compiler flag, not a build.

## The constraint that makes the order matter

DECISIONS (release-mode flash encryption, ~982-985): flash encryption write-protects `SPI_BOOT_CRYPT_CNT` and sets
`DIS_DOWNLOAD_MANUAL_ENCRYPT`, and the eFuse bits are one-way, so **a provisioned device can never take a plaintext
UART flash again**. D57 records the budget that goes with it: one digest block for the Secure Boot key, two blocks for
XTS-AES-256 flash encryption, one for the DS HMAC key - four of six used, two spare, one of the spares is what a
Secure Boot key rotation needs, and block 9 cannot take the XTS purpose because of
`SOC_EFUSE_BLOCK9_KEY_PURPOSE_QUIRK`.

So the ordering rule for everything below is not "what is most important" but "what can be proved before the first
burn". Anything that consumes an eFuse bit has to be right the first time, which means it is built and tested last,
not first.

## What is built, with evidence

| thing | state | evidence |
| --- | --- | --- |
| VLA ban (rule 1) | enforced by the build | `-Wvla -Werror` at components/qareen/CMakeLists.txt:48 |
| unbounded string functions (rule 3) | no `strcpy`, `strcat`, `sprintf`, `gets`, `alloca` in `components/qareen/src` | grep at cc64859; `fgets` with `sizeof` is the only one that appears |
| stack protector | on | `-fstack-protector-strong`, same line as the flags above |
| signature path | ECDSA P-256 over SHA-256, one path for manifest, token and (D133) the library | hb_crypto.h:58-61 |
| trust root | one key, first use, chain as authority, five states decided at boot | hb_trust.h:1-20 |
| record writes | atomic: tmp, full-length write, flush, fsync, rename | hb_store.c:144-157 |
| fuzzing | one target (RSN parsing) and a `fuzz` directory | host/tests/fuzz_rsn.c, host/tests/fuzz/ |

## What is decided and not built

| thing | decision | what exists |
| --- | --- | --- |
| flash encryption | D53, and the release-mode entry above | `# CONFIG_SECURE_FLASH_ENC_ENABLED is not set` (sdkconfig:496) |
| secure boot | D53, D57's eFuse budget | `# CONFIG_SECURE_BOOT is not set` (sdkconfig:495) |
| eFuse HMAC key (purpose 8) as the card root | the sealed-form entry, D57 | nothing in `components/qareen/src` reads an eFuse |
| AES-GCM sealing of artefacts | D134 | no AES or GCM anywhere in `components/qareen/src`; mbedTLS has both enabled (sdkconfig:2358, :2364) |
| library signature | D133 | the verify function exists; nothing verifies a library |
| hiding vs refusing | D135 | capability filter built (hb_caps.c:93-102); the refusal record is the launch path's |

## The twelve memory rules, one line each

Rules 1, 2 and 3 are held by the build (above). The rest are convention today, and a study that called them "rules"
without saying so would be the fault this document is about:

- **4. Lengths carried, not inferred.** Held by review. No gate reads a signature for a `len`/`cap` pair.
- **5. Checked arithmetic.** Not built: no overflow helpers in `hb_types.h` or the core headers at cc64859.
- **6. Ownership written down.** Held by review, per struct comment.
- **7. Static allocation at boot.** Held by convention; the ring and the UI objects are static.
- **8. No allocation in an ISR.** Held by convention.
- **9. Arena per subsystem with a high-water mark.** Not built: no arena or high-water code in the tree.
- **10. Poison on free, canaries.** Not built: no `0xA5` poison, no canary field.
- **11. No packed structs for wire formats.** Held by review; no gate greps for `__attribute__((packed))`.
- **12. No recursion over attacker depth.** Held by review; the RSN parser has a depth limit and the fuzz target
  exercises it, and that is the only parser with one measured.

## The first thing to build

**The AES-GCM container (D134)**, in this order and for these reasons:

1. It can be built and proved on the host: a container written and read back through mbedTLS needs no eFuse, no
   board and no provisioning, and a suite can hold both directions plus the tamper case (a flipped byte fails the
   tag).
2. It is the claim the device makes most loudly - "artefacts are sealed" - and today it is a decision with no code.
3. Everything downstream needs it: the library (D133) is an artefact, the record's digest refers to a sealed payload,
   and the card's own UI half (item 25's last piece) has nothing to show until a container exists.

What it must not do: read the eFuse key on the host. The host path takes a test key, the device path takes the eFuse
HMAC, and the difference is a compile-time choice with the test key refused in any build that ships.
