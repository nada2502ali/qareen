# Terminal brief: facts for the writer

Facts with file and line, gathered 2026-12-14 at main 0d81d98c. No recommendations.

## The command set (measured, and it is not seven)

The dispatcher is `components/qareen/src/core/hb_console.c`. Its own command table does not exist: it
is a chain of `strcmp(line, ...)` at these lines, which is the measured set:

| line | command | note |
|---|---|---|
| hb_console.c:420 | `verify` | evidence chain verification |
| hb_console.c:444 | `head` | chain head |
| hb_console.c:457 | `claims` | the capability register |
| hb_console.c:461 | `radio` | |
| hb_console.c:493 | `time` | |
| hb_console.c:500 | `unlock` | |
| hb_console.c:514 | `checkpoint` | writes an evidence checkpoint |
| hb_console.c:525 | `trust` | |
| hb_console.c:547 | `scope` | |
| hb_console.c:556 | `detect reset` | |
| hb_console.c:588 | `detect known ...` | |
| hb_console.c:619 | `detect forget ...` | |
| hb_console.c:630, :667 | `case ...` / `case` | |
| hb_console.c:709 | `manifest` | |
| hb_console.c:715 | `lock` | |
| hb_console.c:769 | `perm revoke-all` | |

The recovery shell is a second dispatcher: `hb_console_readonly.c:109` `help`, `:110` `info`.

So the set is sixteen command words plus a recovery shell, not seven. If a document says seven, the
document is describing an earlier tree and the writer should be told the measured number.

Whether each command goes through the permission mask or straight at the HAL is **not** in this
brief: it is one grep per command at the sites above and I did not run it. That is the first thing
the writer or the next run should fill in.

## The permission mask

`components/qareen/src/core/hb_perm.h:6` `bool hb_perm_check(uint32_t mask);`
`hb_perm.h:7` `hb_result_t hb_perm_grant(uint32_t mask);` - operator action, logged
`hb_perm.h:8` `hb_result_t hb_perm_revoke(uint32_t mask);`

An app asks with `hb_perm_check()`; a command would call the same function. The masks themselves are
in the same header.

## The evidence chain

`components/qareen/src/core/hb_chain.h:25` `hb_chain_init()`
`hb_chain.h:30` `hb_chain_step()` - the hash step, returns the next head
`hb_chain.h:32` `hb_result_t hb_chain_append(hb_chain_t *c, const void *record, size_t len);` - the call
that writes a record
`hb_chain.h:37` `hb_chain_verify()`

What a record carries is `hb_chain.h:10-23` (`HB_CHAIN_*`, the record length limit and `hb_chain_t`).

The console's own use of it: `hb_console.c:353` `hb_evidence_checkpoint_write(blob, n, why, ...)`,
`:385-389` `hb_evidence_case_begin_unverified` / `hb_evidence_case_begin` / `hb_evidence_case_new`,
`:422` `hb_evidence_verify(why, ...)`, and `:358` the chain signature path
`<storage root>/cases/<case>/chain.sig`.

**Whether an unwritable chain refuses the action is not established here.** `hb_console.c:180` carries
a comment about not treating an accepted call as evidence, which is where the answer starts, but the
refusal path itself was not read.

## Input paths per board

`components/qareen/src/ui/hb_input_indev.h:18` `bool hb_input_can_type(void);`
`hb_input_indev.c:371` - the answer: built-in keys are asked of the board profile
(`board_has_keys(hb_profile_active())`), and a serial keyboard backend is asked rather than assumed;
the comment at `:373-377` says the USB and BLE backends will answer here when they land.

Which boards carry keys is in `components/qareen/boards/manifests/*.json` (six: cardputer, safe-s3,
t-deck, t-display-s3, t-embed, t-embed-cc1101). Which of them are declared-but-undriven is recorded
in D100 for the T-Deck keyboard; the per-board table itself was not read for this brief.

## Scrollback

`components/qareen/src/core/hb_types.h:9` `#define HB_LOG_RING 160`
`hb_log.c:13` the ring is `static hb_log_entry_t s_ring[HB_LOG_RING];`
`hb_log.c:96-97` a write advances the head and counts a drop once the ring is full.

So the log ring holds 160 entries and drops the oldest; `app_terminal.c:148` records that the terminal
showed six lines of it and said nothing about the rest (Q303, closed).

## What this brief does not answer

1. Per-command: permission mask or straight at the HAL.
2. Whether an unwritable evidence chain refuses the command that needed it.
3. The per-board typing table (which boards have keys, and which of those are undriven).
