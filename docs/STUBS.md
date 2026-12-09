# Host stubs: what is an input, what is a sink, and what swallows the logic

Written after Q207, when the host config stub turned out to return the default for every key and
drop every write: the comparison that detects a rollback (Q134) had never run on the host, in a
tree where it had existed since it was written. A stub that swallows a write turns a comparison
into a constant, and a constant always agrees with itself.

Three classes, and only the third is dangerous:

- **input** - returns a value the code under test consumes, and keeps no state a comparison depends
  on. Safe, and the label says which value is synthetic.
- **sink** - accepts output nothing reads back (a log line, a published event). Safe unless a
  behaviour is *only* visible there, and then it is invisible to every test.
- **swallow** - accepts a write the code later reads back, or answers "fine" for an operation whose
  result the code compares. These make a check pass by construction. Two were found in the tree
  (Q206 closed's evidence write, Q207's config store); the rest are listed below so the next one is
  visible before it costs a night.

## host/render/stubs.c - the render harness

The harness renders screens. It does not press buttons, has no radio, no card and no scheduler, so
most of what it stubs is legitimately absent. The distinction that matters: **a frame proves what
the screen draws, never what the product's own code decides.** Nothing a rendered frame shows about
saving a setting, writing a record or verifying a PIN is evidence about the product.

| symbol | class | what it hides | action |
| --- | --- | --- | --- |
| `hb_evidence_write` | **swallow** | returns HB_OK with a fake digest, writes nothing. This is the stub that hid Q206 closed: every claim about the record path through the harness was a claim about this function. | recorded here; the record path is covered by `host/tests/test_evidence.c` against a real card, and the harness must never be cited for it |
| `hb_evidence_count` | swallow | returns 2, a constant, so a screen that shows a count shows a fixture | same |
| `hb_config_set_bool`, `hb_config_set_str` | **swallow** | drop the write | fixed in the tests stub (Q207); here it stays, with the comment below |
| `hb_config_get_str` | swallow | returns the default for every key, so a screen that saves and re-reads a setting draws the default and looks correct | comment added at the function |
| `hb_config_writes` | swallow | returns 0 always: a counter that never moves is the "number that does not move when the input does" symptom | comment added |
| `hb_lock_verify` | **swallow** | returns true for any PIN, so an "unlocked" frame proves nothing about `hb_lock.c` | comment added; the lock's own verification needs its own suite |
| `hb_perm_check`, `hb_perm_grant`, `hb_perm_revoke` | input, but load-bearing | a permission mask the harness sets. `hb_perm.c` is not compiled into the render build, so an ALLOW frame proves this mask, not the product's rules | comment added |
| `hb_sys_state` | input | declared numbers, every one labelled `HB_SRC_DECLARED`, which the launcher draws as `~` | fine: the label travels with the value |
| `hb_boot_id` | input | 0, visibly not an identity | fine |
| `hb_time_clock`, `hb_time_unix`, `hb_time_source_str` | input | clock unset, -1, "unset" - what a device that never synced reports | fine |
| `hb_boot_trust_check`, `hb_boot_trust_state` | input | ABSENT, "no manifest on this device" | fine |
| `hb_hal_wifi_capture_stats` | input | 0 frames, 0 drops | fine |
| `hb_crypto_verify_msg` (non-`HB_HOST_CRYPTO` build) | input | no verifier, so nothing can install a token; `make render-crypto` links the real one | fine, and the comment says so |
| `hb_task_start` | sink | returns HB_ERR: there is no scheduler | fine, it refuses rather than pretending |
| `hb_task_cancel`, `hb_task_should_stop`, `hb_task_finish` | sink | no-ops | fine |
| `hb_event_publish*`, `hb_event_subscribe` | sink | events are dropped, so a screen that refreshes on an event cannot be shown refreshing | fine for frames; not evidence about `hb_event.c` |
| `hb_netmgr_*`, `hb_web_*` | sink | report "not running" and accept start/stop | fine; `hb_netmgr_effect_ap_on` honestly returns HB_ERR_NO_HW |
| `xSemaphore*` | plumbing | one thread, so a mutex guards nothing | fine |
| `hb_sys_tick`, `hb_display_attach_group` | sink | no-ops | fine |

## host/tests/stub_hal.c - the test suites

| symbol | class | what it hides | action |
| --- | --- | --- | --- |
| `hb_config_get_str`, `hb_config_set_str` | was **swallow**, now input | returned the default for every key and dropped every write, so Q134's rollback comparison never ran | fixed: a 24-slot table, which is the storage the comparison reads |
| `hb_hal_storage_usage` | input, but it fixes the answer | 1.3 MB used of 3.9 MB, so the Q125 "refused: needs N KB, M KB free" branch can never fire in a suite | open: a suite needs to set the numbers so the refusal is exercised |
| `hb_hal_storage_mounted` | input | always true, so "storage is not mounted" cannot be reached | open, same shape as above |
| `hb_hal_storage_root` | input | `$HB_CARD_ROOT`, so each suite owns a card | fine |
| `hb_time_unix`, `hb_time_source_str` | input | a fixed instant and "stub" | fine |
| `hb_scope_current` | input | `SCOPE-STUB` | fine |
| `xSemaphore*` (weak) | plumbing | no locking | fine |

## host/tests/stub_log.c

| symbol | class | what it hides | action |
| --- | --- | --- | --- |
| `hb_log_write` | sink | every log line is discarded, so a behaviour that only shows up in the log (for example "index line for X did not land") is invisible to a suite | open: a suite that wants to assert on a log line needs a ring to read, and `hb_log.c` itself is real in the render build |

## The rule this leaves

A stub is an input only while nothing compares against what it returns. The moment product code
reads back something the stub wrote, the stub is the logic under test and must be linked for real
or replaced with storage. When a new stub is added, it gets a line in this file and one of these
three words next to it.

## What observes the failure (added with Q212 closed)

A stub becomes a settable input only if a branch under test can still observe its failure. If making
it settable removes the last path where its failure changes an outcome, it is a swallow with a knob,
and the branch should be deleted rather than fed. One line per stub that is now settable:

| stub | setter | what observes the failure |
| --- | --- | --- |
| `hb_evidence_write` | `stub_evidence_set_write_result` | `app_mission` renders the last-save outcome as a row, so a scene that asks for a failure sees the row change. The count is derived from the writes the scene made, not from a constant. |
| `hb_evidence_count` | `stub_evidence_set_count` | the same row shows the number; with the count derived, it moves when the scene writes. |
| `hb_config_get_str` / `set_str` / `get_bool` / `set_bool` | none needed - a real table | a scene that saves a value and re-reads it renders the value it saved. Before Q212 closed the write was dropped and the default was drawn, which looked correct. |
| `hb_task_start` | `stub_task_set_start_result` | the app's own row reports the start. What it still cannot show: the task body never runs here, so a frame that depends on the task having done something is a stub render and its filename says so. |
| `hb_hal_storage_mounted`, `hb_hal_storage_usage` (test stub) | `stub_storage_set` | `hb_evidence_write` refuses with "needs N KB, M KB free", so a suite can now reach the Q125 reserve refusal that a fixed 1.3 of 3.9 GB made unreachable. |
| `hb_time_source_str` | not settable | returns "unset", which is what a device that never synced reports; "stub" was a value the device can never write into a record. |

## What the frames did and did not change (Q212 closed)

Every app frame was rendered before and after the settable stubs, and compared byte for byte: all
sixteen are identical. The layout reports are not: `app-mission` draws "Artifacts this session" from
the count, and it read 2 before and 1 after (1, not 0, because the harness performs one write). The
row sits at y=385 in a 320x240 frame, so it never reaches a pixel unless the card is scrolled to it.
That is the honest answer to the question the six refusal frames raised: the fabricated count never
appeared in any frame, because the row it lives in is off-screen in the default scroll position. A
frame that shows it has to be taken with the card scrolled, and it is correct now.

## host/tests/stub_hal.c - the suites' card

| symbol | class | what it hides | what observes the failure |
| --- | --- | --- | --- |
| `hb_hal_storage_usage` | **was a swallow, now an input** (Q223) | returned HB_OK for every call, so `free_kb` was 2600000 in every record any suite ever wrote and the `-1` branch Q185 closed's fix created was dead where it could be checked. The earlier note here credited the Q125 reserve refusal, which is a different branch in a different file. | settable with `stub_storage_usage_rc(HB_ERR)`; `hb_gate_free_kb()` returns -1 and `test_gate` asserts the record's `"free_kb":-1` (proved to fail: with the branch returning 0, the suite reports `FAIL unmeasurable card: free_kb 0, want -1`) |
| `stub_storage_set` | input | the card's used and total KB | it had **no caller in host/** before Q223 - a settable stub nobody set. `test_gate` now calls it |
