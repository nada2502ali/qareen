# 10 - Verified platform facts

**Scope.** The six `[verify]` items left open in files 05-09, answered against the pinned platform source tree.

**Platform pin.** ESP-IDF `v5.5.6`, target `esp32s3`, vendored Mbed TLS `3.6.7` (submodule commit `2b96dd8eebe880f304c69976b3c2fa0c5100cbb6`).

**Method.** Each answer was read from the source tree at the tag, at `raw.githubusercontent.com/espressif/esp-idf/v5.5.6/<path>`, including the `.rst` and Kconfig files the rendered documentation is generated from. Symbol names and line numbers are given so a claim can be re-checked. Where no source settles the question, the item says so and stops instead of choosing the most plausible option.

**Checked on.** 2026-12-07.

## 10.1 Verdicts

| # | Item | Answer | Status |
| --- | --- | --- | --- |
| 1 | ECDSA Secure Boot v2 on ESP32-S3 | Not available on this part. RSA-PSS with a 3072-bit key only | Settled |
| 2 | DS peripheral: key size and where the key lives | RSA-1024 to RSA-4096; private key parameters in flash, AES-encrypted, key derived from a 256-bit HMAC eFuse key | Settled |
| 3 | Mbed TLS EdDSA / Ed25519 verification | Not available in a stock v5.5.6 build; no config option exposes it | Settled, with one build-config re-check |
| 4 | XTS-AES-256 write throughput | No published figure for this part. A documented defect and its fix are the only primary evidence; the number must be measured | Not settled by any source |
| 5 | Hardware stack guard on ESP32-S3 | Not available on this part in v5.5.6 | Settled |
| 6 | Anti-rollback budget | 16 increments on ESP32-S3 (16-bit eFuse field); no `factory` or `test` partitions allowed | Settled |

Three of the six change what files 05, 06 and 09 currently say. The corrections are listed in 10.9.

---

## 10.2 Item 1 - Is ECDSA Secure Boot v2 available on ESP32-S3?

**Answer.** No. On ESP32-S3 the only Secure Boot v2 scheme is RSA-PSS with a 3072-bit key. The ECDSA v2 scheme exists in the bootloader Kconfig but its dependency is a SoC capability that ESP32-S3 does not declare, so it cannot be selected for this target.

**Holds for.** ESP-IDF v5.5.6, target esp32s3.

**Evidence.**

- `components/soc/esp32s3/include/soc/soc_caps.h`: declares `SOC_SECURE_BOOT_V2_RSA 1`, `SOC_EFUSE_SECURE_BOOT_KEY_DIGESTS 3`, `SOC_SUPPORT_SECURE_BOOT_REVOKE_KEY 1`. It contains no `SOC_SECURE_BOOT_V2_ECC` at all.
- `components/bootloader/Kconfig.projbuild`: `config SECURE_BOOT_V2_ECC_SUPPORTED` (line 471) `depends on SOC_SECURE_BOOT_V2_ECC` (line 474). `config SECURE_SIGNED_APPS_ECDSA_V2_SCHEME` (line 556) `depends on SECURE_BOOT_V2_ECC_SUPPORTED && (SECURE_SIGNED_APPS_NO_SECURE_BOOT || SECURE_BOOT_V2_ENABLED)` (line 558). The scheme choice defaults to `SECURE_SIGNED_APPS_RSA_SCHEME` when `SECURE_BOOT_V2_RSA_SUPPORTED` (lines 526-527).
- `docs/en/security/secure-boot-v2.rst` lines 11-13: the per-target substitution is `IDF_TARGET_SBV2_SCHEME:default="RSA-PSS"` and `IDF_TARGET_SBV2_KEY:default="RSA-3072"`, with ECDSA listed only for esp32c2, esp32c61, esp32c6, esp32h2, esp32p4 and esp32c5. Line 172 describes Secure Boot v2 with ECDSA P-384 as available only on targets that support the ECDSA scheme.
- Signature parameters, same file line 253: RSA-PSS per RFC 8017 section 8.1.1, SHA-256, MGF1, salt length 32 bytes.
- Related and worth recording: `soc_caps.h` has no `SOC_ECDSA_SUPPORTED` either, so `CONFIG_MBEDTLS_HARDWARE_ECDSA_SIGN` (`components/mbedtls/Kconfig` line 609, `depends on SOC_ECDSA_SUPPORTED`) is not available on ESP32-S3. The DS peripheral is the only asymmetric hardware on this part.

**What this changes for the design.**

- File 05 already assumes RSA-3072 for the boot chain. That assumption is now settled rather than inferred, so the `[inferred]` hedge on line 35 and the "until we confirm" wording on line 44 can go.
- The signing key in the offline custody plan is an RSA-3072 key used with PSS, SHA-256, MGF1 and a 32-byte salt. Any HSM or air-gapped signing tool must support those exact parameters, not just "RSA".
- Three key digests exist (`SOC_EFUSE_SECURE_BOOT_KEY_DIGESTS 3`) and individual keys can be revoked (`SOC_SUPPORT_SECURE_BOOT_REVOKE_KEY 1`). The rotation plan of burning the second digest and revoking the first is supported by the hardware, as file 06 assumes.
- There is no ECDSA path to fall back to on this part, and no ECDSA accelerator for application-level signing. Anything that signs on the device is either RSA through DS or ECDSA in software.

---

## 10.3 Item 2 - DS peripheral: key size, and where the private key actually lives

**Answer.** The DS peripheral signs with RSA keys from 1024 to 4096 bits on ESP32-S3. The RSA private key parameters are **not** in eFuse: they are stored in flash, AES-encrypted, and the AES key is derived by HMAC from a 256-bit key burned into an eFuse key block. The software passes the peripheral the eFuse key block ID and purpose, the address of the encrypted parameters, and the message.

**Holds for.** ESP-IDF v5.5.6, target esp32s3.

**Evidence.**

- `components/esp_ds/include/esp_ds.h`: `ESP_DS_SIGNATURE_MAX_BIT_LEN = SOC_RSA_MAX_BIT_LEN`; the length enum defines `ESP_DS_RSA_1024`, `ESP_DS_RSA_2048`, `ESP_DS_RSA_3072`, `ESP_DS_RSA_4096`.
- `soc_caps.h`: `SOC_DS_SIGNATURE_MAX_BIT_LEN (4096)`, `SOC_RSA_MAX_BIT_LEN (4096)`, `SOC_DS_KEY_PARAM_MD_IV_LENGTH (16)`, `SOC_DS_KEY_CHECK_MAX_WAIT_US (1100)`.
- `docs/en/api-reference/peripherals/ds.rst`: line 9 (RSA signing with pre-encrypted parameters), line 16 (the private key parameters for the RSA signature are stored in flash, AES-encrypted, with the HMAC module used as a key-derivation function), line 18 (the software supplies the eFuse key, its purpose, the location of the encrypted parameters, and the message), line 34 (the eFuse key block ID used for the HMAC), line 54 (a randomly generated 256-bit `HMAC_KEY`), line 56 (the `HMAC_KEY` is burned into eFuse and is readable only by the DS peripheral), line 62 (the encrypted parameters are kept in flash and passed to the peripheral).
- eFuse budget on this part, `docs/en/security/flash-encryption.rst` lines 109-111: `BLOCK_KEYN` with N from 0 to 5, one 256-bit block for XTS_AES_128 and two blocks for XTS_AES_256. `soc_caps.h` line 525 adds `SOC_EFUSE_BLOCK9_KEY_PURPOSE_QUIRK`: the block that maps to eFuse block 9 cannot be used with the XTS-AES key purpose on this part.

**What this changes for the design.**

- File 06's provisioning table says the device identity key sits in an "eFuse key block, encrypted by the HMAC key". That is wrong in an operationally important way. What gets burned is only the 256-bit HMAC key; the RSA key parameters are a flash blob that must be written to a dedicated partition and must survive reflashing, factory reset and OTA. The provisioning runbook needs a step that writes and then reads back that blob, and the blob needs a home in the partition table.
- Key-block budget with our choices: one digest block for the Secure Boot key, two blocks for XTS-AES-256, one block for the DS HMAC key. That is four of six, leaving two spare, one of which the rotation plan needs for the second Secure Boot digest.
- Do not place XTS key material in the block affected by `SOC_EFUSE_BLOCK9_KEY_PURPOSE_QUIRK`.
- The DS key check has a bounded wait (`SOC_DS_KEY_CHECK_MAX_WAIT_US` = 1100 us) before it reports a key error. A provisioning station that reports "DS key error" after roughly a millisecond is describing a mismatched or missing HMAC key, not a broken part.
- The message length handed to DS is fixed by the algorithm; we sign a padded hash, not arbitrary-length data. The evidence-signing design in file 05 must pre-hash.

---

## 10.4 Item 3 - Is Ed25519 (EdDSA) verification available in Mbed TLS on this build?

**Answer.** Not in a stock v5.5.6 build. ESP-IDF's Mbed TLS configuration header neither enables nor disables EdDSA, IDF's Mbed TLS Kconfig has no option for it, and the vendored Mbed TLS 3.6.7 default configuration and PSA crypto configuration contain no EdDSA or Ed25519 option either. Making it available would mean patching the Mbed TLS configuration inside the IDF tree, which we would then own and maintain across IDF upgrades.

**Holds for.** ESP-IDF v5.5.6 (Mbed TLS 3.6.7), default configuration.

**Evidence.**

- `components/mbedtls/port/include/mbedtls/esp_config.h` (1491 lines): zero matches for `EDDSA` or `ED25519`, case-insensitive. The file does carry the per-curve switches it supports, for example `MBEDTLS_ECP_DP_SECP256R1_ENABLED` gated on `CONFIG_MBEDTLS_ECP_DP_SECP256R1_ENABLED` (lines 459-462) and the Curve25519 switch (lines 505-508).
- `components/mbedtls/Kconfig`: zero matches for `EDDSA` or `ED25519`. It does expose `MBEDTLS_HARDWARE_ECDSA_SIGN` (line 609), which as noted in 10.2 is unavailable on ESP32-S3.
- Mbed TLS at the pinned submodule commit: `include/mbedtls/build_info.h` reports `MBEDTLS_VERSION_STRING "3.6.7"`. In that same commit, `include/mbedtls/mbedtls_config.h` and `include/psa/crypto_config.h` both contain no `EDDSA` or `ED25519` option.
- Cross-check that the tree was read correctly: the same searches do find the ECDSA options and the Curve25519 and Curve448 switches, so the absence above is an absence in the configuration, not a failed fetch.

**What remains open, and how to close it.** Absence from four configuration files is strong but is not the same as a compile-time negative. The one-step check is to grep `build/config/mbedtls/mbedtls_config.h` in our own build directory after configuring, and to compile a two-line call to the Ed25519 verification entry point. Until that is done, treat this item as settled for planning and unconfirmed for shipping.

**What this changes for the design.**

- File 05 line 77's `[verify]` becomes a settled "no", with the reason stated as "not exposed by the platform", not "we chose not to".
- The manifest signature stays ECDSA P-256 in software, which the platform does support. Ed25519 stays on the Pi side, where libsodium provides it. The asymmetry between the two ends is now a platform fact and should be documented as such, because it looks like an inconsistency to a reviewer.

---

## 10.5 Item 4 - XTS-AES-256 write throughput

**Answer.** No source at the pin publishes a throughput figure for XTS-AES-256 writes on ESP32-S3, and this document will not invent one. What the sources do establish is the mechanism, one publicly measured defect with numbers, the fix for that defect, and the condition under which the fix applies.

**Holds for.** ESP-IDF v5.5.6, target esp32s3, for the mechanism and the code path. The measured numbers below come from a different part and a different IDF version and are quoted as history, not as our figure.

**Evidence.**

- Mechanism, `docs/en/security/flash-encryption.rst` line 720: when `{IDF_TARGET_CRYPT_CNT}` has an odd number of bits set, all flash content accessed through the MMU flash cache is transparently decrypted. The cost of encryption on the read path sits inside the cache path, not in an extra software copy.
- That file contains no throughput, latency or benchmark statement for XTS in either key size.
- Measured defect, espressif/esp-idf issue #12553 (IDFGH-11415, "esp_ota_write unexpectedly slow on encrypted flash", filed against v4.4.6 on an ESP32-D0WD-V3): an 8 KB block written by `esp_ota_write()` took 400 ms with flash encryption on against 25 ms with it off; an HTTP OTA of the same image took 67 s against 11.7 s. A later measurement in the thread reports 105 ms against 25 ms for the same 8 KB block.
- Root cause, from the same thread: plaintext writes go in `CONFIG_SPI_FLASH_WRITE_CHUNK_SIZE` chunks (8192 bytes by default), while encrypted writes were issued in chunks of at most 64 bytes, each taking the flash guard. The reporter measured 47 ms of the ~100 ms inside the guard acquisition alone.
- Fix: commit `6953b51b3a2c1bb15abb043b7809d4452243ac67`, "fix(spi_flash): Improve encryption write performance", 2023-11-14, `components/spi_flash/esp_flash_api.c`, +58 -27.
- The fixed shape is present in v5.5.6. In `components/spi_flash/esp_flash_api.c`, `esp_flash_write_encrypted()` (line 1337) computes `lock_once = esp_ptr_in_dram(buffer);` so a source buffer in internal RAM takes the flash lock once for the whole write instead of once per chunk, and falls back to per-chunk locking only when the source is elsewhere. The same function requires the address to be 16-byte aligned (line 1358) and the length to be a multiple of 16 (line 1367), and prepares data through a 64-byte `encrypt_buf`.
- Which implementation runs is a build question: the IDF implementation of this function is compiled under `#if !CONFIG_SPI_FLASH_ROM_IMPL || ESP_ROM_HAS_ENCRYPTED_WRITES_USING_LEGACY_DRV || CONFIG_SPI_FLASH_FREQ_LIMIT_C5_240MHZ`, so whether our build executes this code or the ROM's own routine depends on our sdkconfig and the ROM capabilities of the part.

**What this changes for the design.**

- File 05's open item 4 stays open, but it is now a measurement task with a defined method rather than a literature search. Measure on our own hardware: time an `esp_flash_write_encrypted` of a 64 KB buffer with `esp_timer_get_time()`, once with the source buffer in internal DRAM and once with it in PSRAM, on the real partition layout.
- Design rule that follows from the code regardless of the number: stage OTA image bytes in **internal DRAM** when writing to an encrypted partition. A PSRAM-sourced write fails `esp_ptr_in_dram()` and drops back to per-chunk locking, which is the case the issue measured as slow. This is a concrete, checkable rule for the OTA path in file 05.
- Alignment: encrypted writes need 16-byte aligned addresses and 16-byte multiple lengths. The OTA writer must not hand the flash layer odd-sized fragments.

---

## 10.6 Item 5 - Hardware stack guard on ESP32-S3

**Answer.** `CONFIG_ESP_SYSTEM_HW_STACK_GUARD` cannot be enabled on ESP32-S3 in v5.5.6. The option depends on `SOC_ASSIST_DEBUG_SUPPORTED`, and ESP32-S3's capability header does not declare it. On this part the available stack-overflow protection is the FreeRTOS canary check, plus the debug watchpoint option in development builds.

**Holds for.** ESP-IDF v5.5.6, target esp32s3.

**Evidence.**

- `components/esp_system/Kconfig` lines 636-643: `config ESP_SYSTEM_HW_STACK_GUARD`, `bool "Hardware stack guard"`, `depends on SOC_ASSIST_DEBUG_SUPPORTED && !SECURE_ENABLE_TEE`, `default y`, help text "trigger a panic interrupt when Stack Pointer register goes out of allocated stack memory bounds".
- `components/soc/esp32s3/include/soc/soc_caps.h`: no occurrence of `ASSIST` in any case, so the dependency is false and the option is not selectable for this target.
- Control at the same tag: `components/soc/esp32c3/include/soc/soc_caps.h` line 65 defines `SOC_ASSIST_DEBUG_SUPPORTED 1`, and `components/hal/esp32c3/include/hal/assist_debug_ll.h` exists. The equivalent esp32s3 path does not exist at the tag. The symbol is target-specific, not renamed.
- What is available instead, `components/freertos/Kconfig` lines 375-385: `config FREERTOS_WATCHPOINT_END_OF_STACK`, `default n`, which uses the last debug memory watchpoint to panic or break as soon as the last 32 bytes of a task stack are overwritten; the help text states it costs one hardware watchpoint and can fire up to 28 bytes early.

**What this changes for the design.**

- File 09's Kconfig table row for `CONFIG_ESP_SYSTEM_HW_STACK_GUARD` marked `[verify]` must be corrected: the option does not exist for our target. Anywhere in files 07 to 09 that leans on a hardware stack guard as a memory-corruption mitigation for S3 has to drop that claim, because it is not a control we can turn on.
- The replacement pair is `CONFIG_COMPILER_STACK_CHECK_MODE_STRONG` (canaries, already in the table and available) and `CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK` for development builds only, since it consumes a watchpoint and adds debug friction.
- This is a real reduction in defence in depth against stack smashing on the handheld, and the threat model in file 07 should say so plainly rather than implying parity with parts that have the hardware guard.

---

## 10.7 Item 6 - Anti-rollback: how many steps, and what constrains the partition table

**Answer.** On ESP32-S3 the secure version field in eFuse is 16 bits wide, and the documentation states this allows 16 anti-rollback increments in the lifetime of the device. A partition table used with anti-rollback must not contain a partition with subtype `factory` or `test`. Only OTA partitions roll back.

**Holds for.** ESP-IDF v5.5.6, target esp32s3.

**Evidence.**

- `docs/en/api-reference/system/ota.rst` line 155: `{IDF_TARGET_SECURE_VERSION_EFUSE_BITS:default = "16", esp32 = "32", esp32c2 = "4", esp32c5 = "9"}`, so 16 bits on ESP32-S3.
- Same file line 157: anti-rollback prevents rollback to an application with a security version lower than the one programmed in eFuse.
- Same file line 211: the number of bits in the `secure_version` field is limited to that width, which means that many anti-rollback increments are possible.
- Same file line 213: factory and test partitions are not supported in the anti-rollback scheme, and the partition table should not contain a partition with subtype `factory` or `test`.
- Same file line 125: only OTA partitions can be rolled back; the factory partition is not rolled back.
- Same file line 217: the number is carried in the application image's `esp_app_desc` structure and is set by `CONFIG_BOOTLOADER_APP_SECURE_VERSION`. The eFuse field width can be reduced from its default with `CONFIG_BOOTLOADER_APP_SEC_VER_SIZE_EFUSE_FIELD`.

**What no source settles.** None of the files read describes what happens at the moment the sixteenth increment is used up: there is no documented error, message or prescribed procedure for a device that has exhausted the field. `[inferred]` The consequence is that the next release cannot be marked newer than the last, so it cannot be protected against a downgrade to that last version; but this is inference from the bit budget, not documented behaviour, and it should be confirmed on a bench device before the first production burn.

**What this changes for the design.**

- File 05's statement of "16 steps ever, 16-bit field" is correct and can stay.
- File 05's open item 5 stays open, and it is a policy decision rather than a technical one: decide the increment ladder and write it into `DECISIONS.md` before the first production burn. With 16 increments, an increment per release is not affordable; increments belong to security fixes only.
- `CONFIG_BOOTLOADER_APP_SEC_VER_SIZE_EFUSE_FIELD` can only shrink the field. Choose the width deliberately, because it cannot be widened later.
- The partition table must avoid `factory` and `test` subtypes entirely, which also removes the "erase otadata to fall back to factory" recovery trick from the field recovery plan.

---

## 10.8 What was checked and not found

- No throughput, latency or benchmark figure for XTS-AES or XTS-AES-256 flash writes exists in `docs/en/security/flash-encryption.rst` at the pin.
- No documented failure mode for an exhausted anti-rollback field exists in `docs/en/api-reference/system/ota.rst` at the pin.
- No EdDSA or Ed25519 option exists in the four configuration files listed in 10.4.
- The ESP32-S3 Technical Reference Manual was not read for this file. The DS key-block and signature-length facts come from the SoC capability header and the IDF DS documentation, which is the source the build itself uses. A TRM cross-check of the DS chapter remains worthwhile before the provisioning runbook is frozen, because the TRM is where the peripheral's own constraints are stated.

## 10.9 Corrections to files 05, 06 and 09

| File | Location | Change |
| --- | --- | --- |
| `05-update-and-evidence-crypto.md` | 3.1, the `[inferred]` paragraph about ECDSA | Replace with the settled statement: ECDSA Secure Boot v2 is not available on ESP32-S3 in v5.5.6 because the SoC capability is absent; cite this file, item 1 |
| `05-update-and-evidence-crypto.md` | 3.1, "Rejected: ECDSA for the boot chain, until we confirm support" | Change to "not available on this part", not "not yet confirmed" |
| `05-update-and-evidence-crypto.md` | 4.x, the Ed25519 rejection | Drop the `[verify]`; the reason is that the platform does not expose EdDSA, not that we have not checked |
| `05-update-and-evidence-crypto.md` | 6.x peripheral table, DS row | Key size is RSA-1024 to RSA-4096 on this part; parameters live in flash, the HMAC key in eFuse |
| `05-update-and-evidence-crypto.md` | 8.x evidence chain, "ECDSA P-256 ... by the device key in the DS peripheral" | The DS peripheral signs RSA, and this part has no ECDSA peripheral. Either sign RSA-PSS through DS, or sign ECDSA P-256 in software and say so |
| `05-update-and-evidence-crypto.md` | 5.10 open items 1, 2, 3 | Close them, pointing at this file |
| `06-key-provisioning-lifecycle.md` | key inventory, device identity key row | The eFuse holds only the 256-bit HMAC key; the RSA key parameters are an AES-encrypted flash blob that needs its own partition and a write-and-verify provisioning step |
| `09-embedded-c-hardening.md` | required-Kconfig table, `CONFIG_ESP_SYSTEM_HW_STACK_GUARD` row | Not available on ESP32-S3 in v5.5.6; remove it and state what is available instead |

## 10.10 How to re-check

```sh
T=v5.5.6
B=https://raw.githubusercontent.com/espressif/esp-idf/$T

# Item 1
curl -s $B/components/soc/esp32s3/include/soc/soc_caps.h | grep -n 'SECURE_BOOT\|ECDSA'
curl -s $B/components/bootloader/Kconfig.projbuild | grep -n 'ECC_SUPPORTED\|RSA_SCHEME\|ECDSA_V2'

# Item 2
curl -s $B/components/soc/esp32s3/include/soc/soc_caps.h | grep -n 'SOC_DS_\|SOC_RSA_MAX'
curl -s $B/docs/en/api-reference/peripherals/ds.rst | grep -n -i 'flash\|hmac\|efuse'

# Item 3
curl -s $B/components/mbedtls/port/include/mbedtls/esp_config.h | grep -ci 'eddsa\|ed25519'   # 0
curl -s $B/components/mbedtls/Kconfig | grep -ci 'eddsa\|ed25519'                          # 0

# Item 4
curl -s $B/components/spi_flash/esp_flash_api.c | grep -n 'lock_once\|esp_ptr_in_dram\|esp_flash_write_encrypted'

# Item 5
curl -s $B/components/soc/esp32s3/include/soc/soc_caps.h | grep -ci 'assist'                # 0
curl -s $B/components/soc/esp32c3/include/soc/soc_caps.h | grep -n 'ASSIST_DEBUG'           # control: present

# Item 6
curl -s $B/docs/en/api-reference/system/ota.rst | grep -n 'SECURE_VERSION_EFUSE_BITS\|anti-rollback\|factory'
```
