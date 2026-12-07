# Qareen master plan

One plan for the whole project. This file sequences the work and says, for each
item, whether it can be closed without a physical board. It does not replace the
documents below; it orders them.

## What already exists

| Artifact | What it is | Gap it leaves |
| --- | --- | --- |
| `docs/PLAN.md` + `docs/PLAN-REVIEW.md` | the phase-1 build plan and its critical review | written before the design system, the crypto layer, the rename and the defect register; stale on all four |
| `docs/PHASES.md` | per-area honest status: written / compile-verified / not written | no dates, no ordering, no exit criteria |
| `docs/DECISIONS.md` | D1-D73, the engineering decisions with rationale | not traced to acceptance tests (defect register P5) |
| `docs/FEATURE-MATRIX.md` | feature x board x state | no defect column |
| `docs/FAILURE-CHECKLIST.md` | 8 protected / 13 change needed / 1 cannot protect | not sequenced |
| `docs/REPO.md`, `docs/FLASHING.md` | licence table, pin sources, deploy key, burn procedure | repo not created yet |
| `docs/RESEARCH/01-17` | reference study, threat model, hardening, defect register | file 17 is not in this tree; it lives in the research agent's workspace |
| `docs/WORKING-METHOD.md` | study, understand, plan, review, fix, implement | the method, not the plan |

What a master plan adds: the order, the exit criteria per phase, a test id for
every decision, and the defect register folded in so no item is "done" by
opinion. That is this file.

## Phases and exit criteria

**No board today.** There is no ESP32-S3 in the project and one is being
sourced, so Phase 0 has no date. The seven hardware-dependent defects stay open
with no date attached and must not gate software work: everything closable in
software is sequenced ahead of them, and their test ids stay live so they can
run the day a board arrives.

**Phase 0 - truth on the panel.** Board bring-up on one T-Embed CC1101: panel,
input, SD, radio presence, self-test. Exit: one device boots, runs the intro,
and the self-test reports only what answered. Blocks every hardware claim.

**Phase 1 - the toolkit and the screens.** The sixteen `hb_*` functions, then
launcher, apps and settings rebuilt on them, then the intro. Exit: no screen
instantiates an LVGL widget class; every user-visible string comes from the
claim register.

**Phase 2 - the claim register.** Capability states (PROVEN / UNPROVEN /
REFUSED / effect not verified), stat provenance (measured / declared /
unavailable), coverage line on the idle screen. Exit: a string not in the
register fails review; no screen can draw a success state it did not observe.

**Phase 3 - update, evidence, provisioning.** Signed A/B update with rollback
health check, evidence export with a standalone verifier, the nine-stage
provisioning flow with the DS blob partition. Exit: an update that fails its
health check rolls back on its own; an exported package verifies off-device.

**Phase 4 - the authorisation gate.** The signed scope token, the broker holding
the radio capability, enforcement against radio parameters. Exit: no shell can
transmit outside a signed scope. This is the user's decision to build; until
then the UI says what exists.

**Phase 5 - release.** Repo on `nada2502ali`, flashing guide, lawful-use
statement, per-board self-test published per release. Exit: a stranger can flash
a board and get a working device from the repo alone.

## The 36 defects, by workstream

Counts from file 17: 6 blocker, 12 high, 12 medium, 6 low, 5 process.

**Closable here, no board needed** - wording, structure, and code that can be
verified by build and host test: B6 (claim register + verification status), B4
(copy that describes what exists, plus the token design), B5's structure (chain
forward integrity, export format, method statement wording), H1-H5 (config and
runbook corrections), H9-H12 (capability lists, authorisation model, effect
read-back), the medium and low rows that are documentation or code structure,
and P4/P5 (land the research, give every decision a test id).

**Needs the physical board** - cannot be closed in this environment, and must
not be reported as closed: B1 (the bench test that decides whether deauth is
permitted at all), B2's coexistence penalty, H5's XTS write throughput, H6's
capture loss rate, H7's PMF behaviour on a real network, H11's date-code and
errata checks per board, P3's hardware CI rig, and every timing in the design
package.

**Needs the user's decision** - B3 (lawful-use statement and legal review before
any sale), B4 (whether the gate gets built now or after release), the repo
visibility and name, and the burn policy for production units.

**Legal, not engineering** - B3. No amount of code closes it.

## Test id convention

Every decision row in `docs/DECISIONS.md` gets a test id in the same row:
`T-<area>-<n>`, where area is `geo`, `claim`, `crypto`, `update`, `boot`, `ui`
or `hw`. A decision without a test id is open by definition (register P5). Tests
that need hardware are marked `hw` and stay open until Phase 0 runs.

## Order of work from here

1. Claim register header and the capability states, then `hb_tile` against it.
2. Launcher, apps and settings rebuilt on the toolkit; intro rebuilt on the same
   primitives.
3. Contrast assertion and the 8x mark dump wired into the render harness.
4. Phases 3 and 4 in that order, because the update path is what makes a
   shipped gate recoverable.
5. Phase 0 runs the moment a board exists, and its results land in this file.
   Until then nothing in the repo may describe a hardware behaviour as observed.
