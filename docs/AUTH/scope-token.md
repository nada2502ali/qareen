# The signed scope token

Status: built, compile-verified on the device build, policy tested on the host.
No token has been signed and verified on hardware, because there is no hardware.

## Why it exists

The gate in `hb_gate.c` asks four questions before an effect runs: what the claim
register decided, what image is running, whether a scope is authorised, and what
the operator granted. Three of those four are facts the device can check for
itself. The fourth was a boolean set by a button on the Mission Center screen,
and a boolean the UI owns is a boolean anyone with the UI owns. A buyer reads
that as a demo.

A token replaces the boolean with a signed statement about a specific job:

- **who** authorised it (an operator name, in the signed bytes),
- **what** it covers (a target scope and a set of effects, not a blanket yes),
- **until when** (a not-before and a not-after instant, plus a session cap),
- and **which case** it belongs to, so the evidence records it produces can be
  attributed to the job they were made for.

The device verifies the signature itself. The UI can request, display and install
a token; it cannot create one, and it cannot turn confirmation on.

## Wire format

Fixed width, little endian, no JSON and no padding, so a parser cannot be talked
into reading a field at a different offset than the signer wrote it.

| offset | size | field |
| --- | --- | --- |
| 0 | 4 | magic `QRT1` |
| 4 | 1 | version, 1 |
| 5 | 1 | flags: bit 0 = issued as a session cap (no wall window); any other bit refuses the token |
| 6 | 2 | body length, must be 120 |
| 8 | 8 | token id |
| 16 | 24 | operator, UTF-8, NUL padded |
| 40 | 24 | scope name |
| 64 | 20 | scope CIDR |
| 84 | 16 | case id |
| 100 | 4 | effects, one bit per `hb_effect_t` |
| 104 | 8 | not before, unix seconds |
| 112 | 8 | not after, unix seconds |
| 120 | 4 | max session seconds, 0 means the token sets no cap |
| 124 | 4 | key id |
| 128 | 2 | signature length |
| 130 | .. | DER ECDSA P-256 signature over SHA-256 of bytes `[0,128)` |

The signature covers the header as well as the body, so the version and the flags
are as signed as the scope is.

## Verification order, and why it is that order

`hb_token_verify()` in `hb_token.c`:

1. format: length, magic, version, flags, body length, signature length;
2. field sanity: every text field is NUL terminated and printable, the effects
   mask is non-zero and has no bit this build does not have, the window is not
   empty;
3. the signature, through one callback;
4. the clock, then the window;
5. the scope, and a `/0` is refused.

Signature before policy is deliberate. A refusal that names "expired" for bytes
nobody signed would tell an operator their token was fine except for the clock,
which is a lie that leads them to the wrong fix.

## Two expiry modes, and they are never the same thing

The device has no battery-backed clock. `hb_time.h` states the rule: nothing
pretends to know the date until the network has told it. So a token is issued in
one of two modes, and the flag byte says which:

| flags bit 0 | mode | what bounds it | where it runs |
| --- | --- | --- | --- |
| 0 | **wall window** | not-before and not-after, plus an optional cap | only with a disciplined (SNTP) clock |
| 1 | **session cap** | the cap alone; the window fields must be zero | anywhere, including a device that has never been on a network |

The rules that keep the two apart:

- A **wall-window token on a device without a disciplined clock is refused**, with
  `no trusted clock, so an expiry cannot be checked`. It does not fall back to its
  cap. Falling back would be a different authorisation from the one the operator
  signed, and the operator would have no way to know which one they got.
- A **session-cap token must carry a cap and must not carry a window.** Both
  violations are refused as a malformed token, not repaired, because a token that
  carries both is a token whose author meant something the format cannot say.
- **A device that loses its clock after install stops honouring a wall token.**
  `hb_scope_token_valid()` re-reads the mode and the clock on every call, so a
  wall token does not continue on the cap when SNTP drops.
- **The mode is named wherever the token is shown.** Mission Center's Expiry row
  and the terminal's `expiry` line read `wall window`, `session cap` or `none`,
  and every authz and effect record carries `"mode"` beside `"clock"`.

The monotonic mode is a deliberate, labelled relaxation for field use: the device
can be authorised without a network, and it says on screen and in the record that
the only bound is the session cap. The long-term answer for a real window is a
hardware RTC on the board; that is a product decision and is not built.

## What an expiry does to a live action

`hb_scope_confirmed()` is not a flag. It is `active && token_installed &&
hb_scope_token_valid()`, and the last of those re-reads the session cap and the
wall window every time it is asked. So a token that runs out while an operator is
mid-job stops unlocking the next action, and the refusal reason in the log and
the evidence record says expired, not "no scope".

## Not a blanket yes

A valid token is not permission for everything. `hb_token_covers()` answers for
one effect and one target:

- the effect's bit has to be set in the token;
- if the action names a target address, the address has to fall inside the
  token's scope;
- the window has to still hold at the moment of the call.

`hb_gate_eval()` gained a fifth input for this and a fifth refusal,
`refused: the token does not cover this action`. It is checked after the scope and
before the operator's capability bits, because it is a narrower statement than
"there is a valid scope" and a wider one than "this operator has the capability".

## The evidence record

Every gate decision, allowed or refused, appends an `authz-NNNNN.json` record to
the case through `hb_evidence_write()`, which hashes the artifact, chains the
metadata and only then lets the index claim it exists:

```
{"effect":"...","decision":"...","target":"...","token":"...","operator":"...",
 "scope":"...","case":"...","clock":"...","time_unix":...,"monotonic_ms":...}
```

Allowed decisions are recorded too. A chain of only refusals cannot answer "who
authorised this, for what, and when", which is the question a client asks after
the job.

The record is not written on the host render harness (`HB_HOST_BUILD`): the
harness has no card and no clock, and a frame that showed an authorised scope
there would be the harness inventing an authorisation. The harness stubs the
clock to `unset` and the signature check to "key unknown" for that reason.

## What is built, and what is not

Built:

- `hb_token.c/.h`: format, the two expiry modes, verification order, policy.
  Held by `host/tests/test_token.c`, which prints its own count on every run. The
  number lives in that line and not here: a design document that copies a suite's
  count is a figure that goes stale without anyone noticing, which is what happened
  to the two this page used to carry (Q312 closed).
- `hb_crypto_verify_msg()`: one ECDSA P-256 path, now used by both the manifest
  check and the token, so there is one place a signature is verified.
- `hb_scope_install_token()` and `hb_scope_install_token_file()`: the only doors
  to a confirmed scope. `hb_scope_confirm()` is gone.
- `hb_gate_eval()` fifth input and fifth refusal; `hb_gate_check_target()`.
- The authorisation record in the evidence chain.
- Mission Center installs a token from `<storage root>/tokens/token.qrt` and
  shows its id and operator instead of a yes/no. The terminal's `scope` command
  prints the same two fields.
- `make tests` in `host/render`, so both vector sets run on every push.
- `hb_effect.c/.h`: an effect carries a proof. `hb_effect_run()` gates, runs and
  records the outcome with whatever the effect could observe; `hb_effect_record()`
  records an outcome for a site that gates at the hardware boundary. Two records
  per gated run, and they answer different questions: "may it run, under what
  token" and "what did it do, and what was observed". The GPIO app is the first
  user: it drives a pin, reads it back, and the record carries `proved` and the
  observation. The IR front end records `proved=false` because no receiver is in
  the loop, rather than passing a return code off as evidence.

Not built, and named so nobody assumes it:

- **A signer.** The token is signed by a provisioning station, which is a
  separate machine. Nothing on the device can mint a token, by design. The
  station's tooling does not exist in this tree yet, so no end-to-end signed
  token has been produced here; the host vectors use a 32-bit hash as a stand-in
  for the signature and say so in the file header.
- **Revocation.** A token that is valid is valid until it expires. Revoking one
  early needs a distribution path and a list on the device, and neither exists.


## Four review passes

**Pass 1, logic.** One door to a confirmed scope, one signature path, one place
that decides what a token covers, one CIDR parser (moved into `hb_token.c` so the
module that polices a `/0` owns the parse). The refusal order is signature, then
clock, then window, then scope, then effect, then capability, and each step's
reason is a distinct code with a distinct sentence. Every field is length-checked
before it is read. An unknown flag or an unknown effect bit refuses the whole
token rather than running with the parts that line up.

**Pass 2, truth.** A token cannot be created on the device, so no screen can show
an authorisation the operator did not receive. An expired token unlocks nothing
and says expired. A wall-window token never degrades onto the session cap, and a
session-cap token cannot be issued without a cap. The harness cannot render an authorised scope
at all. The doc says plainly that no signed token has been produced in this tree
and that nothing is PROVEN without hardware.

**Pass 3, pixels.** Mission Center on t-deck shows the Token row with `none` and
the Operator row with `-` on a device that has no token, and the app frame's
claim row is unchanged. The terminal prints `token none`. No frame shows a
hardware-sounding value it did not get from a verified source.

**Pass 4, build and tests.** Device build green for esp32s3 (`idf.py -B build
build`), host render builds and renders all 16 apps, `make tests` green and
`make docs-check` green. The two counts this line used to carry were that day's and
neither matched the tree by the time the row was read; `make tests` prints today's,
and this record keeps the fact rather than the figures (Q312 closed).

## Open questions for the parent

1. **The signing key is decided: the DS peripheral path**, the same one that
   signs the evidence head. A PEM on a workstation would make the token only as
   good as that file, and the token now unlocks every tier-2 row. The station's
   tooling is still not in this tree.
2. **The field case is decided: the labelled session-cap mode** is built and
   named on screen and in the record. A hardware RTC remains the long-term answer
   for a real wall window on an air-gapped device.
3. **Revocation**, if a token is ever issued for a job that gets cancelled.
