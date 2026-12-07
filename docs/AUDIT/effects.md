# Every place the device acts on the world

One table, kept by hand because the tree is small enough to keep by hand, and
checked at every review. A call site that changes something outside the device
belongs in this table, and a call site in this table that does not go through
`hb_effect_run()` or `hb_effect_record()` is a defect.

The gate answers "may this run". The record answers "what happened, and what was
observed". A return code is neither: `HB_OK` from a driver means the call was
accepted, not that anything reached the world.

| Call site | What it does to the world | Class | Gated by | Proof it can carry | Record |
| --- | --- | --- | --- | --- | --- |
| `app_gpio` drive | sets a pin level on the header | `HB_EFFECT_GPIO_DRIVE` | `hb_effect_run` | the pin read back: `read-back=1` | yes, `proved` when the read-back agrees |
| `hb_hal_ir_tx` | emits infrared | `HB_EFFECT_IR_TX` | the HAL, at the hardware boundary | none: no receiver in the loop | yes, `proved=false`, `kind=rx-count` |
| `hb_hal_wifi_scan` | was: probe requests on every channel (D88) | `HB_EFFECT_RADIO_TX` if active | - | - | passive now: nothing to record |
| `hb_hal_ble_scan` | was: SCAN_REQ to every advertiser (D88) | `HB_EFFECT_RADIO_TX` if active | - | - | passive now: nothing to record |
| `hb_hal_nfc_poll` | would drive the reader field and read a UID | `HB_EFFECT_RADIO_TX` | `hb_effect_run` when it is built | the UID it read: `uid=04A2...` | not yet: the call is a stub that returns `HB_ERR` |
| `hb_hal_subghz_*` | nothing: no transmit is compiled in | - | - | - | - |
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
