# Item 11b / Q357: the baseline writer, its reader, and the record a verifier can find

Status: step 1 done (`5c220e4`), steps 2-4 open. Process order: study, understand (this document), critical
review, then the fix, then code. Every statement below names the line it was read from at `5c220e4`.

## 1. What is there now

- `hb_detect_baseline_add(ssid, sec, bssid)` - `hb_detect.c:164`. Appends to a fixed RAM array `s_base`, refuses
  at the ceiling with a log line (Q189), truncates the SSID at 32 bytes.
- `hb_detect_baseline_forget(ssid)` and `hb_detect_baseline_list(out, max)` - added at `5c220e4`, with R4d-R4j.
  The way back and the reader that did not exist.
- `hb_detect_baseline_count()` - the only reader before that, and it answers how many, never which.
- `hb_detect_reset()` - clears the tables including the baseline, from the console's `detect reset`, recorded as
  an ungated RAM-only action (`hb_console.c:299-320`).
- Callers of `hb_detect_baseline_add`: `host/tests/test_detect.c` and, after `5c220e4`, nothing else in the
  product. No console command, no app, no screen. The feature "mark a network known" exists, is tested, is
  documented, and no operator can reach it.
- `HB_EFFECT_BASELINE_SET` declares `scope_token` in `HB_EFFECT_AUTH_LIST` and has no writer: no call site
  records it, so the row's sentence - "the change goes in the chain with the authority that made it" - is false
  today in the only way that matters.

## 2. What the item owes

1. A writer: one function that changes the baseline through the gate.
2. A reader: a way to answer "which networks is this device choosing not to alert on".
3. Findability: a verifier answers "what did this operator choose not to be told about" by filtering records.

## 3. Findability, and what `FORMATS.md` has to say

Answered before the design, because a record nobody can find is not a control: if the answer were "read the
chain", the writer and the reader would be wasted work.

**The baseline answer.** Two records describe each change. The authorisation record (`authz-*.json`) carries
`"effect":"baseline_set"`, the decision, `"authority":"scope_token"`, the case, the operator, the scope, the
time, and `"boot_id":"%08lx"`. The outcome record (`effect-*.json`) carries the same effect key and a proof of
`baseline_add` or `baseline_forget` whose value is `<ssid>/<security class>/<bssid>`.

So the question is a filter: the records whose effect is `baseline_set` and whose decision is `allow`, read for
add or forget, and the silenced set is the adds minus the forgets in chain order.

**The boot is already in the record.** The auditor's correction, and it makes the work smaller than the first
plan said: `HB_GATE_REC_FMT` at `hb_gate_record.c:23-28` writes `boot_id` on every authorisation record and has
done since Q185 closed. A baseline mark applies to the boot that made it, and the field to scope that claim has been
there all along with nothing reading it. So the closure is a reader, not a new field - the same family as Q302 closed
and Q357 itself: a field written, never read, is a field that may as well not exist.

**The section is per effect, not per record.** Q360's structure, because it costs the same paragraph and turns
the section into something a verifier can use for all thirteen effects: for each effect, what can change after
the record is written, and what the reader has to reconstruct it with.

| effect | what can change after the record | what the reader reconstructs with |
| --- | --- | --- |
| SCOPED_APP | the permission grants | the mode is recorded; the grants are not (Q360) |
| RADIO_TX | whether the authorising scope was still live | nothing: the scope lifecycle leaves no record (Q321 closed) |
| DEAUTH, JAM, FLOOD, CRED_CAPTURE | the same | the same (Q321 closed) |
| CARD_WRITE | whether the file is still on the card | the proof digest ties the record to the bytes, not to their presence |
| IR_TX | nothing yet: gated at `hb_hal_ir.c:15` behind a function nothing calls (Q154) | - |
| ERASE | everything: the state it destroyed is gone | nothing on the device; the record is the only account |
| GPIO_DRIVE | the pin level | neither record carries it (Q360) |
| CONSOLE_WRITE | the sequence of writes | the chain order, which the reader must read in order |
| LOCK_SET | the PIN | the sequence: a clear is itself a LOCK_SET record |
| BASELINE_SET | the RAM table, at every reboot | `boot_id` in the authorisation record, and the proof's add or forget |

Two sentences go beside the table, because they are facts an operator needs before handing a case over, not
disclaimers:

- a baseline mark applies to one boot; a record whose boot id is older than the chain's latest and has no
  matching mark after it means that network is not known on the device now;
- the chain contains the SSIDs and BSSIDs of networks the device marked known. A BSSID can be located from
  public databases, so a chain from a device used while travelling is a record of where it has been. Not hashed:
  a hashed BSSID still correlates across the records of one chain, so it would cost a verifier the ability to
  identify the network and give the operator almost nothing back.

## 4. Design

**Where the writer lives: `hb_baseline.c`, not `hb_detect.c`.** Measured at `5c220e4`+1: putting
`hb_effect_run_gated` into `hb_detect.c` made `test_detect` link `hb_sys.c` and fail on `heap_caps_get_free_size`,
`hb_hal_power_battery` and `hb_hal_board_psram_total_kb`. `hb_detect.c`'s own header says it is pure - "no LVGL,
no radio, no allocation" - and it is the file the rule vectors test. The gated writer is a different layer and
gets its own file, so the rule engine keeps its dependency-free contract and the writer gets a suite that links
the gate.

**`hb_baseline_set(ssid, sec, bssid, forget, source)`** in `hb_baseline.c`:

- builds a small context and calls `hb_effect_run_gated(HB_EFFECT_BASELINE_SET, 0, source, body, &ctx, &d)`;
- returns `HB_ERR_PERM` when the gate refuses, so a caller can tell a refusal from a failure;
- the body applies the change through `hb_detect_baseline_add` / `hb_detect_baseline_forget` and fills the proof
  with `baseline_add` / `baseline_forget` and the value `<ssid>/<class>/<bssid>`. The boot id is not duplicated
  into the proof: the authorisation record already carries it.

**One caller now, one later.** The console commands `detect known <ssid> <sec> <bssid>` and
`detect forget <ssid>` go through the existing `console_write_effect(name, HB_EFFECT_BASELINE_SET, body, ctx)`
(`hb_console.c:208`), so the PIN requirement, the gate, the refusal text and the record are the ones every other
console write gets. `detect known` with no argument lists the baseline through the reader.

The caller that matters is the Defense app: a finding on screen already holds the SSID, the class and the BSSID,
so "mark this known" needs no typing. That is a cell in the action bar and belongs with the bar's measured work
(item 10). Both callers call the same gated function rather than each having its own path.

## 5. The negatives the tree will carry

1. `hb_baseline_set(..., forget=true)` for an SSID that is not there returns `HB_ERR_ARG` and changes nothing.
2. The same call with no scope token returns `HB_ERR_PERM`, the baseline is unchanged, and the console prints
   the refusal - measured through the decision out-parameter, not read off the code.
3. A successful add writes an outcome record whose proof names the SSID and `baseline_add`; a forget names the
   same SSID and `baseline_forget`, so a verifier cannot mistake one for the other.
4. `hb_detect_baseline_list` with a short buffer returns the number it wrote and does not overrun (R4i, landed).
5. `detect known` with no argument lists nothing and says so on a fresh device.

## 6. Critical review, with the decisions taken

- **The baseline stays RAM only** - his decision, and the reason is the record: a silence that expires at reboot
  is the safer default, and the operator re-affirms the decision each boot instead of marking a network known
  once and leaving it silent for months. No persistence. If he ever wants it, that is a new item.
- **The BSSID is recorded and stated plainly**, not hashed, for the reason in section 3.
- **Two callers, one gate.** The console and the app action must both call `hb_baseline_set`, never the body,
  or the second caller becomes a path that changes the baseline with no record - the Q353 closed defect elsewhere.
- **What this does not do.** It does not add the Defense app cell (item 10 owns the bar), it does not make the
  baseline persistent, it does not touch the detection rules, and it does not start Q360.

## 7. Order of work

1. ~~`hb_detect_baseline_forget` and `hb_detect_baseline_list` with their host tests~~ - `5c220e4`.
2. `hb_baseline.c` and `hb_baseline.h`, with a suite that links the gate: the four negatives above.
3. The console commands, the help text under the right heading, and the per-boot sentence in the reply.
4. `FORMATS.md`: the section in 3, table included.
5. Gates: `make tests`, `make warn`, `host/tests/cbmc/run.sh`, `docs-check`, target build.
