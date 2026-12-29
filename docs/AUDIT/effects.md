# Every place the device acts on the world

One table, kept by hand because the tree is small enough to keep by hand, and
checked at every review. A call site that changes something outside the device
belongs in this table, and a call site in this table that does not go through
`hb_effect_run()` or `hb_effect_record()` is a defect.

The gate answers "may this run". The record answers "what happened, and what was
observed". A return code is neither: `HB_OK` from a driver means the call was
accepted, not that anything reached the world.

Two rows here were false when the audit read this file: the pin drive was recorded
but never gated (it called `hb_effect_record()` after driving the pin), and the
Settings screen started the management AP and the file server with no gate, no
record and no permission check while the console refused the same action. Both
now run through `hb_effect_run_gated` with the proof below, so the table describes
the code again rather than describing the intent.

| Call site | What it does to the world | Class | Gated by | Proof it can carry | Record |
| --- | --- | --- | --- | --- | --- |
| `app_gpio` drive | sets a pin level on the header | `HB_EFFECT_GPIO_DRIVE` | `hb_effect_run_gated` | the pin read back: `read-back=1` | yes, `proved` when the read-back agrees |
| Settings: access point | brings up the management AP and the file server | `HB_EFFECT_CONSOLE_WRITE` | `hb_effect_run_gated`, the same body the console runs | the AP read back: `ap_running=1` | yes, `proved` when the read-back agrees |
| Settings: transfer switch | enables the transfer token path | `HB_EFFECT_CONSOLE_WRITE` | `hb_effect_run_gated`, the same body the console runs | the switch read back: `xfer=1` | yes, `proved` when the read-back agrees |
| `hb_hal_ir_tx` | emits infrared | `HB_EFFECT_IR_TX` | the HAL, at the hardware boundary | none: no receiver in the loop | yes, `proved=false`, `kind=rx-count` |
| `hb_hal_wifi_scan` | was: probe requests on every channel (D88) | `HB_EFFECT_RADIO_TX` if active | - | - | passive now: nothing to record |
| `hb_hal_ble_scan` | was: SCAN_REQ to every advertiser (D88) | `HB_EFFECT_RADIO_TX` if active | - | - | passive now: nothing to record |
| `hb_hal_nfc_poll` | would drive the reader field and read a UID | `HB_EFFECT_RADIO_TX` | `hb_effect_run` when it is built | the UID it read: `uid=04A2...` | not yet: the call is a stub that returns `HB_ERR` |
| `hb_hal_subghz_*` | nothing: no transmit is compiled in | - | - | - | - |
| `hb_web` GET /get | a capture leaves the card, over the management AP | `HB_EFFECT_CARD_READ` | `hb_gate_check` at hb_web.c, before a byte is read | the outcome record names the file, the bytes sent and whether the client took the whole file (`web:capture`) | yes, `proved` when the gate allows and the record lands; a client that stops mid-file records `proved=false` |
| `hb_web` GET /files | the inventory of captures on the card: every name the device holds | `HB_EFFECT_CARD_LIST` | `hb_gate_check` at hb_web.c, before the directory is opened | the gate's decision record, naming the management token as the authority | yes, `proved` when the gate allows and the record lands |
| `hb_web` GET / | a fixed page naming the endpoints and the header a client sends | - | - | - | no: no capture name and no count of them is in the body, so there is nothing to authorise and nothing to record |
| `hb_web` GET /status | device state: board, versions, uptime, heap low, the register's claim counts, the transfer flag | - | - | - | no: no capture name and no count of captures is in the body - the counts are the register's claims, not the card's contents |
| `hb_web` POST /put | a file arrives into the inbox | `HB_EFFECT_CARD_WRITE` | `hb_gate_check` at hb_web.c:257 | the digest of what was written and that it was renamed into place (`web:inbox`) | yes |
| `app_files` | reads the tree; no write path exists | `HB_EFFECT_CARD_WRITE` / `HB_EFFECT_ERASE` when one does | - | the file read back and hashed | - |
| `app_terminal` | reads module and radio state | - | - | - | - |

## The rule this table is here to enforce

A new call site that changes the world is written in this table before it is
written in code, and it names the proof it will carry. If it cannot name one, it
records `proved=false` with the reason - the IR front end is the model: it says
"nothing to observe yet" rather than dressing a return code up as evidence.

## What the audit found

Two scans were transmitting while D54 and the README said the Wi-Fi and BLE paths
are receive-only. Both are passive now (D88). That is the failure mode this table
exists to catch: a claim in a document and a call in a HAL drifting apart, with
every test green because no test asks whether the radio is quiet.

## The shape of the tree, in three numbers

These three belong together, because separately each one flatters the tree:

- **Effect census** (this file): 10 call sites that could touch the world. 3 run through
  `hb_effect_run_gated` and carry a read-back, 1 (IR) is recorded at the HAL boundary with
  `proved=false`, 1 (NFC poll) is a stub that returns an error, and 3 effect classes -
  `ERASE`, `CARD_WRITE`, `RADIO_TX` - have zero call sites anywhere in the tree.
- **Write table**: 19 places that mutate the card (6 write-opens, 5 renames, 8 removals) in
  3 files. Every writer now takes its own temp name and renames into place (Q130).
- **Caller count**: 297 non-static definitions, 83 with no caller outside their own file.

## The recurring defect is not a missing guard

It is a correct guard that nothing can call. `hb_store_name_ok` was static inside
`hb_web.c` while the upload path needed it; `hb_store_sync_dir`'s only caller is dead code;
`hb_evidence_verify_head_sig` had no caller at all until Q132 wired it into verify; 83 of
297 non-static definitions have no caller outside their own file. The gate for this is
`make callers`: a new non-static definition with no outside caller fails the build, and the
baseline may only shrink. A green sweep over this tree says the code that runs is fine; it
says nothing about the code that is supposed to run and is never reached.
