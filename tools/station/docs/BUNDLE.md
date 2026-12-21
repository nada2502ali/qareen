# The export bundle (`.qcase`), and the firmware change it needs

FA-1. This is the format the station reads and the exact change the firmware owner
needs to produce it. The station owns the reader and the specification; the
firmware owns the writer.

## Why it has to be the device that writes it

The storage is an internal wear-levelled FAT partition (`partitions.csv`, the
`storage` entry at `0xC20000`, mounted by `hb_hal_storage.c` through
`esp_vfs_fat_spiflash_mount_rw_wl`). There is no removable card, so a workstation
cannot read a case off the flash.

The only retrieval surface today is `hb_web.c`: `/files` lists
`cases/<case>/captures/` and `/get` serves one file from that directory. The
metadata records, `index.jsonl`, `chain/<case>.json` and `chain.sig` cannot leave
the device at all, and the chain is over the metadata bytes. So an export cannot
be assembled by the workstation from what is already reachable: the device has to
write it.

## The container

Little endian. Every field is fixed width.

| offset | size | field |
| --- | --- | --- |
| 0 | 4 | magic, the ASCII bytes `QEXP` |
| 4 | 1 | version, 1 |
| 5 | 1 | flags, must be 0; a reader refuses an unknown bit |
| 6 | 2 | reserved, must be 0 |
| 8 | 4 | `manifest_len` |
| 12 | 4 | `file_count` |
| 16 | 8 | `payload_len`, the sum of every file's bytes |
| 24 | `manifest_len` | the manifest, one line of JSON, UTF-8, no trailing newline |
| 24+`manifest_len` | `payload_len` | the files, concatenated in manifest order |
| last 32 | 32 | SHA-256 over every byte before it |

The trailing digest covers the header, the manifest and every payload, so a
truncated or appended container is refused before anything inside it is parsed.
It is not a signature: it detects damage and casual editing, and the signature
that matters is the checkpoint inside.

## The manifest

One line, no spaces, keys in this order, values as written:

    {"v":1,"case":"CASE-0001","device":"QR-0A1B2C","count":4,
     "head":"<64 lowercase hex>","created_unix":1767225600,"time_source":"sntp",
     "files":[{"name":"case.json","kind":"case","bytes":123,"sha256":"<64 hex>"}, ...]}

- `count` and `head` are what `chain/<case>.json` held at the moment of export. The
  writer does not judge the case and does not invent a state: it copies what parsed.
  Because the chain state is a required entry, a bundle that reaches a reader with
  `null` here is a bundle that was assembled wrongly, and the reader refuses it
  rather than reporting a case it cannot measure.
- `created_unix` is `hb_time_unix()`, so `-1` when the clock was not disciplined,
  and `time_source` is `hb_time_source_str()`: `sntp`, `monotonic-only` or `unset`.
  Advisory: the station reports it and never relies on it.
- `device` is `hb_sys_state()->device_id`, which is `QR-` plus three MAC bytes
  (`hb_hal_board.c`). It is a label, not an identity: a cloner copies the string.
  What binds a record to a unit is the certificate the station issues against the
  device's public key. Nothing should trust this string.
- `files` is in the order the bytes appear, and that order is fixed: `case.json`,
  `index.jsonl`, the chain state, `chain.sig` when present, then the metadata
  records in index order, then the captures in index order. Deterministic, so two
  exports of an unchanged case produce the same bytes and the same digest.
- `kind` is one of `case`, `index`, `chain_state`, `checkpoint`, `metadata`,
  `capture`.
- `name` is a flat file name, never a path: 1 to 64 bytes of `[A-Za-z0-9._-]`, no
  `/`, no `..`. It is the name on the card, so a metadata record keeps its
  `.json.json` ending. The reader refuses a name that `hb_store_name_ok()` would
  refuse, and never joins a name to a path.

A reader must refuse: an unknown version, an unknown flag, a non-zero reserved
field, `file_count` not equal to the length of `files`, `payload_len` not equal to
the sum of `bytes`, any payload whose SHA-256 is not its `sha256`, a duplicate
name, an unknown `kind`, and a trailing digest that does not match.

## What the firmware needs to add

1. A builder that walks the case directory and writes the container, in the order
   above, to a temporary file in `export/`, then `fflush`, `fsync`, `rename`, and
   `hb_store_sync_dir()` on the way out. The same shape as `write_artifact_atomic`
   in `hb_evidence.c`, and for the same reason: an export that is half written
   must leave no file rather than a short one.
2. A space check before the first byte, using `hb_hal_storage_usage()` and
   `HB_EVIDENCE_RESERVE_KB`, exactly as the writer does: an export must not be the
   thing that eats the reserve the evidence chain keeps.
3. A console command:

       export [<case>]

   which defaults to the current case, and prints the path, the byte count, and
   the SHA-256 of the file it wrote, so an operator can compare it with what
   arrives at the workstation.

4. A retrieval branch. `get_file` in `hb_web.c` serves only
   `cases/<case>/captures/<name>`. Add a `bundle=` parameter that serves
   `export/<name>` and nothing else, behind the same `token_ok()` check, the same
   transfer switch and the same `hb_store_name_ok()` name check. Writing the
   bundle into `captures/` instead would be worse than useless: the station's
   check C10 would report it as an artifact on the card that no record names, on
   every case that was ever exported.

## The record, and the gate

An export copies evidence off the device. That is a consequential act and it must
leave a record, with no silent path.

- With a confirmed scope whose token covers `HB_EFFECT_CARD_WRITE`, run the body
  through `hb_effect_run_gated(HB_EFFECT_CARD_WRITE, 0, "console:export", ...)`, so
  the record carries the token id and the proof.
- With no scope active, refuse to run it silently: record it with
  `hb_effect_record_ungated(HB_EFFECT_CARD_WRITE, 0, "console:export", r, &proof)`
  and a fixed proof value saying no scope was active, the same shape `detect reset`
  and the recovery console already use.

The proof for a successful export is the read-back the effect can actually make:
the byte count and the SHA-256 of the file on the card, from `hb_effect_proof_set`
with kind `read-back` and the digest in `proof.digest`. If the file cannot be read
back, `proved` is false and the record says so.

The console's writes already sit behind the PIN when one is set (`Q333`), so the
export inherits that without a second check.

## What the station does with it

`station verify <bundle>` (S3) reads the container, checks the trailing digest
against the bytes (C01), then lays the files out and runs the same checks it runs
on a directory. The bundle's `count` and `head` are compared with `chain.json` and
with the recomputed head, so a bundle whose manifest disagrees with its own
contents is caught rather than believed.

## Open items for the firmware owner

- The command name. `export` is free in the console's dispatch today; `case export`
  would also work.
- Whether an export counts against the evidence reserve as a whole file or is
  refused when the reserve would be crossed. The station prefers refusal: a case
  that cannot be exported is a card that needs emptying, not a case that should
  take the last clusters.
- A size cap. A case of a few hundred records is a few hundred kilobytes; the
  station has no opinion, the device's free space does.
- Whether the bundle's own digest goes in the manifest as well as at the end. It
  cannot: the digest covers the manifest. The trailing field is the only place it
  can live.
