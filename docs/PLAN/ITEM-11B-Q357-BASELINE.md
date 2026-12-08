# Item 11b / Q357: the baseline writer, its reader, and the record a verifier can find

Status: plan, not implemented. Process order: study (done), understand (this document), critical review (section
6), then the fix, then code. Nothing in this document is a claim about the tree; each statement names the line it
was read from at `7ddef2d`.

## 1. What is there now

- `hb_detect_baseline_add(ssid, sec, bssid)` — `hb_detect.c:164`. Appends to a fixed RAM array `s_base`, refuses
  at the ceiling with a log line (Q189), truncates the SSID at 32 bytes.
- `hb_detect_baseline_count()` — `hb_detect.c:181`. The only reader. It answers how many, never which.
- `hb_detect_reset()` — clears the tables including the baseline, called from the console's `detect reset`, which
  records itself as an ungated RAM-only action (`hb_console.c:299-320`).
- `baseline_find(ssid)` — `hb_detect.c:183`, `static`, used by the twin-baseline rule.
- Callers of `hb_detect_baseline_add`: `host/tests/test_detect.c:190,206,224` and nothing else. No console
  command, no app, no screen. The feature "mark a network known" exists, is tested, is documented, and no
  operator can reach it. That is the defect class this project keeps finding: a path that exists, is gated, is
  documented, and that nobody can walk.
- `HB_EFFECT_BASELINE_SET` declares `scope_token` in `HB_EFFECT_AUTH_LIST` and has no writer: no call site
  records it, so the row's own sentence - "the change goes in the chain with the authority that made it" - is
  false today in the only way that matters.

## 2. What the item owes

1. A writer: one function that changes the baseline through the gate, so the authorisation record exists and
   names the authority, the case and the operator.
2. A reader: a way to answer "which networks is this device choosing not to alert on", without a debugger.
3. Findability: a verifier holding the chain answers "what did this operator choose not to be told about"
   by filtering records, not by reading the chain end to end. `FORMATS.md` says how.

## 3. Findability, and what `FORMATS.md` has to say

Answered before the design, because a record nobody can find is not a control: if the answer were "read the
chain", the writer and the reader would be wasted work.

Two records describe one change, and they answer different questions:

- the authorisation record (`authz-*.json`, written by the gate): `"effect":"baseline_set"`,
  `"decision":"allow"`, `"authority":"scope_token"`, the case id, the operator, the scope, the time;
- the outcome record (`effect-*.json`): the same effect key with the proof naming the SSID, its security class,
  the BSSID and `add`/`forget`.

So the answer to "what did this operator choose not to be told about" is: filter the chain for records whose
effect is `baseline_set` and whose decision is `allow`, read each one's proof for the SSID and `add`/`forget`,
and the set of adds minus the set of forgets is the silenced list at that point in the chain. `FORMATS.md` gains
a section saying exactly that, with the field names, so the answer is a query rather than a reading exercise.

## 4. Design

**One gated function, `hb_baseline_set`.** In `hb_detect.c`:

```
hb_result_t hb_baseline_set(const char *ssid, uint8_t sec, const uint8_t bssid[6], bool forget, const char *source);
```

It builds a small context and calls `hb_effect_run_gated(HB_EFFECT_BASELINE_SET, 0, source, body, &ctx, &d)`.
The body applies the change (add via the existing `hb_detect_baseline_add`, forget via a new
`hb_detect_baseline_forget`), and fills the proof with the machine facts a verifier needs: `ssid`, the security
class name, the BSSID as hex, and `add` or `forget`. The gate writes the authorisation record before the body
runs, so a refusal leaves no record that reads as a change and a success leaves both records for one action.

**A forget that does not exist yet.** `hb_detect_baseline_forget(ssid)` removes the entry and shifts the array
down, returning false when the SSID is not there. Both the forget and the "not there" answer are the negative
direction, and both get a test.

**One caller now, one later.** The console command `detect known <ssid> <sec> <bssid>` and `detect forget <ssid>`
go through the existing `console_write_effect(name, HB_EFFECT_BASELINE_SET, body, ctx)` (`hb_console.c:208`), so
the PIN requirement, the gate, the refusal text and the record are the ones every other console write already
gets. `detect known` with no argument lists the baseline through the new reader - the operator's answer to "what
have I silenced".

The caller that matters is the Defense app: when a finding is on screen it already holds the SSID, the class and
the BSSID, so "mark this known" needs no typing. That is a cell in the app's action bar and it belongs with the
bar's measured work (item 10), not bolted on here. The console command is what makes the path reachable today;
the app action is what makes it usable, and both call the same gated function rather than each having its own.

**Reader.** `size_t hb_detect_baseline_list(hb_baseline_entry_t *out, size_t max)` returning the SSID, class and
BSSID of each entry, so the console can print them and a host test can assert them. The existing `count()` stays
for the rule.

## 5. The negatives the tree will carry

1. `hb_baseline_set(..., forget=true)` for an SSID that is not there returns `HB_ERR_ARG` and changes nothing -
   measured by the count before and after.
2. The same call with no scope token reaches `HB_GATE_REFUSED_SCOPE`, the baseline is unchanged, and the console
   prints the refusal - measured through `console_write_effect`'s decision out-parameter, not read off the code.
3. A successful add writes an outcome record whose proof names the SSID and `add`; a successful forget names the
   same SSID and `forget`, so a verifier cannot mistake one for the other.
4. `hb_detect_baseline_list` with a buffer smaller than the entries returns the number it wrote and does not
   overrun - the standard partial-read case, measured at the boundary.
5. `detect known` with no argument lists nothing and says so on a fresh device, rather than printing a header
   over an empty list.

## 6. Critical review, before any code

- **The baseline is RAM only.** `s_base` is a static array with no config backing, so a marked network is
  forgotten at the next boot while the record of marking it survives in the chain. Two defensible answers: make
  the baseline persistent (a config write, which is a card write and would itself need the gate), or state in
  `FORMATS.md` and the console's reply that the list is per-boot and the record is the durable artifact. The
  second is smaller and truthful; the first changes what "known" means and is his call. This document assumes
  the second and says so in the console's output; if he wants persistence, that is a new item, not a silent
  addition here.
- **The BSSID is a privacy fact.** Storing it in the chain is the point (it is how the operator's decision is
  auditable) and it is also a durable record of a network the operator saw. `hb_detect.h:90` already calls
  storing it a privacy decision; the record makes that decision permanent. That is consistent with the product's
  premise - the chain is the product - but it belongs in the `FORMATS.md` sentence rather than being implied.
- **Two callers, one gate.** The console and the app action must both call `hb_baseline_set`, never the body
  directly, or the second caller becomes a path that changes the baseline with no record - the Q353 defect in
  another place. A host test asserts the console path records, which is the one that exists.
- **What this does not do.** It does not add the Defense app cell (item 10 owns the bar), it does not make the
  baseline persistent, and it does not touch the detection rules. If the item is judged to owe the app cell, it
  is not closable in one commit and I will say so rather than call it done.

## 7. Order of work

1. `hb_detect_baseline_forget` and `hb_detect_baseline_list` with their host tests (no gate involved).
2. `hb_baseline_set` with the gate, the proof fields, and the four negative tests.
3. The console commands, the help text under the right heading, and the "per-boot, the record is the durable
   part" sentence in the reply.
4. `FORMATS.md`: the section in 4.
5. Gates: `make tests`, `make warn`, `host/tests/cbmc/run.sh`, `docs-check`, target build.
