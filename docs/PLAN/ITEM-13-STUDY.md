# Item 13 study - whether the first unit burns the fuses

This row is the owner's decision, not a defect and not tree work. The study sets out what the repository says,
where it contradicts itself, what each choice costs and cannot undo, and what must be true before a unit is
touched. It recommends nothing that cannot be undone. No physical board exists, so nothing here was run on a
unit; the IDF facts are read from the vendored IDF v5.5.6 docs and are marked as such.

## What the tree says today

- `sdkconfig` at HEAD: the SoC supports secure boot v2 (RSA) and flash encryption (XTS-AES), and
  `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` is not set. No `CONFIG_SECURE_BOOT`, flash-encryption or NVS-encryption
  option is on. The firmware calls no eFuse function (the rollback-boundary checker, `check_rollback_boundary.py`,
  fails if one appears).
- `docs/RECOVERY.md:18` and `:85`: secure boot and flash encryption are never enabled by this firmware, and no fuse
  is burned, "and it is why this firmware does not turn it on".
- `docs/DECISIONS.md` D35 (secure boot v2 with the key digest in an eFuse slot, no unsigned path), D36 (eFuse
  secure_version reserved for security fixes) and D42 (one key per device, in eFuse) assume the opposite.

So two documents in the tree answer the question in opposite ways, and the build answers "no". That is the
contradiction this row exists to settle. It is not settled by editing a document: whichever way it goes, the other
side has to change.

## What the choices cost (IDF v5.5.6 docs, `docs/en/security/`)

- Flash encryption has a development mode, which lets plaintext images be downloaded repeatedly, and a release
  mode, in which the UART bootloader cannot perform encryption operations and new plaintext images arrive only
  over the air (`flash-encryption.rst:287`, `:522`). Release mode also burns the download-manual-encrypt disable and
  write-protects the encrypt counter (`:220`, `:558`).
- Secure boot v2 stores up to three public-key digests, and each can be revoked (`secure-boot-v2.rst:105-110`).
  A lost signing key with no spare digest is a unit that can never take a new image. RECOVERY.md says the same.
- The UART ROM download mode can be put in secure download mode or disabled entirely (`flash-encryption.rst:577`).
- eFuse bits are one-way. A unit that has been through release-mode encryption cannot take a plaintext UART flash
  again. That is the point of the feature and the reason this is a decision.

## What is not in the tree, and is needed first

Whichever way the decision goes for a unit that ships:
1. A signing step. Nothing signs today (item 14); secure boot with no signer is a unit that cannot be updated.
2. An update path that takes a signed, encrypted image over the air, because release mode leaves nothing else.
   The rollback and A/B pieces D35/D36 describe are not built (`BOOTLOADER_APP_ROLLBACK_ENABLE` is off).
3. A recorded key ceremony: where the signing key lives, who holds the spare digests, and what is written down
   when a unit is provisioned (item 14's provisioning record).
4. A test on a unit that is allowed to be destroyed. There is no board, and no result here counts as one.

## The options, as choices not recommendations

A. First unit burns nothing. Matches RECOVERY.md and the build. D35, D36, D42 stay as a design for a later
   unit and are marked as not applying to unit one. Reversible; costs the claim that the unit's key is in eFuse.
B. First unit runs flash encryption in development mode and secure boot with a spare digest. The key and the
   encryption exist, UART flashing still works until release. Mostly reversible; the fuses it burns are not.
C. First unit goes to release mode. Matches D35 and D42 in full; irreversible; needs everything under "not in the
   tree" first.

## What this row hands up

One decision from the owner: A, B or C for unit one. Until it is made the build stays as it is and RECOVERY.md
stays true. This row is not closed by a document edit; it closes when the decision is recorded in
`docs/DECISIONS.md` with its date and the contradicting side is changed to match. Nothing in this study was
implemented.

## Closed 2026-12-09: option A

The owner chose A: the first unit burns nothing. Recorded as D130 in `docs/DECISIONS.md`, with the reasons in his
words' order and the line that moving a unit to B or C is his explicit decision at that time, on that unit. D35 and
D42 now say they are the release target and name the three preconditions; `docs/RECOVERY.md` says "as it ships"
rather than "never", so the recovery procedure and the release target no longer contradict each other.
