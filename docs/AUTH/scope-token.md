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
| 5 | 1 | flags, 0 today; an unknown bit refuses the token |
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

## The clock is the hard part, and it is answered fail-closed

The device has no battery-backed clock. `hb_time.h` states the rule: nothing
pretends to know the date until the network has told it.

- **No disciplined clock (`HB_CLOCK_UNSET`)**: the token is refused, with the
  reason `no trusted clock, so an expiry cannot be checked`. An expiry that
  cannot be evaluated is not an expiry, and a token that might have expired last
  week must not unlock a radio.
- **SNTP**: the full window is enforced, and re-checked on every gate call, not
  once at install.
- **Monotonic only**: the wall window cannot be placed, so an absolute instant
  that has already passed still refuses, and a token with no session cap is
  refused at install. A cap alone is a bound this device can actually enforce.

This is the one place where the product is deliberately less useful in exchange
for being honest: a device that has never been on the network cannot install a
token at all. The alternative, accepting a token on a clock nobody trusts, is the
defect this whole file exists to avoid.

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

- `hb_token.c/.h`: format, verification order, policy. 23 host checks in
  `host/tests/test_token.c`.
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

Not built, and named so nobody assumes it:

- **A signer.** The token is signed by a provisioning station, which is a
  separate machine. Nothing on the device can mint a token, by design. The
  station's tooling does not exist in this tree yet, so no end-to-end signed
  token has been produced here; the host vectors use a 32-bit hash as a stand-in
  for the signature and say so in the file header.
- **Revocation.** A token that is valid is valid until it expires. Revoking one
  early needs a distribution path and a list on the device, and neither exists.
- **A second clock discipline for the field case.** See the open questions.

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
and says expired. A token with no session cap and no trusted clock is refused
rather than trusted indefinitely. The harness cannot render an authorised scope
at all. The doc says plainly that no signed token has been produced in this tree
and that nothing is PROVEN without hardware.

**Pass 3, pixels.** Mission Center on t-deck shows the Token row with `none` and
the Operator row with `-` on a device that has no token, and the app frame's
claim row is unchanged. The terminal prints `token none`. No frame shows a
hardware-sounding value it did not get from a verified source.

**Pass 4, build and tests.** Device build green for esp32s3 (`idf.py -B build
build`), host render builds and renders all 16 apps, `make tests` green (gate 36
checks, token 23 checks), `make docs-check` green.

## Open questions for the parent

1. **Who holds the signing key, and where does it live?** The token reuses the
   manifest key set, so the answer is whatever already signs manifests. If that
   is a workstation with a PEM on disk, the token's trust is only as good as that
   file. A hardware key (the DS peripheral path already used for the evidence
   head) would be stronger and slower to use.
2. **The field case with no clock.** Today a device that has never been on the
   network refuses every token. If the product has to work air-gapped, the honest
   options are a monotonic-only token mode (cap and no wall window, clearly
   labelled as such on screen) or a hardware RTC. That is a product decision, not
   a code decision, so it is not made here.
3. **Revocation**, if a token is ever issued for a job that gets cancelled.
