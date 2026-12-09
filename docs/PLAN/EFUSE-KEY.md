# The eFuse HMAC key: reading it, and what refuses when there is nothing to read

**What is decided:** the container's key is the eFuse HMAC key, purpose `ESP_EFUSE_KEY_PURPOSE_HMAC_UP` (purpose 8),
and the record layer seals through it (D134, D136). **What is built:** the container and the record layer, both
verified by suites, and neither reachable from the device because nothing reads that key. **What this study is for:**
the read that closes that gap, and the refusals around it.

## Reading is not burning

Reading a provisioned key block burns nothing: the bits were burned at provisioning, which is a different act,
already built and tested, and it stays parked (Q405). Nothing in this work calls `esp_efuse_write_key`,
`esp_efuse_set_key_purpose`, `esp_efuse_set_read_protect`, or any other write path. If a change here could burn a
bit, it is out of scope and the work stops and says so.

## The read

The IDF surface, as the headers in this tree define it (`components/efuse/include/esp_efuse.h`, and the per-chip
`esp_efuse_chip.h` for the purpose enum):

1. `esp_efuse_find_purpose(ESP_EFUSE_KEY_PURPOSE_HMAC_UP, &block)` - is there a block carrying that purpose at all.
   A device that was never provisioned has none, and that is the common case for every board we have.
2. `esp_efuse_read_block(block, key, 0, 256)` - 32 bytes into a stack buffer.
3. The buffer lives for the length of one seal and is zeroed before the function returns. It is never logged, never
   returned to a caller, never stored, and never printed by the console.

`esp_efuse_read_block` fails when the block is read-protected; that failure is a refusal of its own, not an empty
key. The exact read-protection query is to be confirmed against the chip header at implementation rather than
assumed here - what the study fixes is that a read-protected block must never look like a key of zeros.

## The refusals, by name

| state | what the read returns | what the caller sees |
| --- | --- | --- |
| no block carries the HMAC purpose | `HB_SEAL_KEY_UNPROVISIONED` | "no HMAC key block carries that purpose on this device" |
| the block exists and is unused or all zeros | `HB_SEAL_KEY_UNPROVISIONED` | the same sentence: an unprovisioned block is not a key |
| the block is read-protected | `HB_SEAL_KEY_READ_PROTECTED` | "the HMAC key block is read-protected on this device" |
| the read fails for any other reason | `HB_SEAL_KEY_READ_FAILED` | the IDF error code, named |
| 32 bytes read, not all zero | `HB_SEAL_KEY_OK` | the container seals |

**A zero key that seals happily is the worst failure available here**, because it looks exactly like success: every
record seals, every record opens, and none of them is protected. So the read refuses an all-zero block by name, and
the suite asserts that refusal rather than trusting the branch to be unreachable.

## The seam, so the host can prove the refusals

`hb_seal.c`'s device path calls `hb_seal_key_read(uint32_t key_id, uint8_t out[32])`. The device definition lives in
`hb_efuse_key.c` and is excluded from the host build, like every other ESP-IDF source. The host suites provide their
own definition of the same function, which is what lets them prove the mapping without a board:

- a stub that answers `UNPROVISIONED` must make `hb_seal` and `hb_record_seal` refuse with the named reason, and
  nothing must be written;
- a stub that answers `READ_PROTECTED` must refuse with its own sentence, not the unprovisioned one;
- a stub that answers a key, then a stub that answers a different key, must open a record written with the first and
  fail the second with the container's own tag reason - not a generic "record failed".

That last one is the plant the parent asked for, and it is the one that proves the key is doing the work: change the
key and an existing record stops opening.

## What the host proves, and what only a board can

The host proves the refusal mapping, the seal and open through the record layer, the digest identity, and the
key-change plant. The host cannot prove that this chip's eFuse layout carries the purpose we ask for, that a
provisioned part reads back the bytes that were burned, or that a read-protected block fails the way the header
says. Those three are board facts, they go in the register row in those words, and no suite is allowed to stand in
for them. This is the same split as the HOLD wiring row: the wiring is proven, the press is not.

## Order of work

1. `hb_seal_key.h` and the device `hb_efuse_key.c`: the read, the four refusals, the zero check, the zeroing.
2. `hb_seal.c` calls it; the compile-time test key stays for the host build only, and the seal-key gate keeps
   refusing a device build that can reach it.
3. A host suite with the three stubs, and the key-change plant observed red.
4. `hb_evidence.c` seals the record it writes through `hb_record_seal`, keeping the record readable by everything
   that reads records today; the six callers-baseline lines go in that commit, and that commit is the first one in
   this line of work that touches the evidence path at all.
5. The row, with the host/board split above written into it.

## Not in scope

Provisioning, the burn path, key purposes on the part, and any UI that reports key state. Reading only.
