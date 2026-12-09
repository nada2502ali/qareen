# Q383 closed - the config layer erases the whole partition and says nothing

**Row:** `Q383 closed | open | read@7e3afa1 | hb_config_init erases the whole NVS partition on a version change or a full
partition, silently removing the PIN, the grants, the case id, the AP secrets and the per-case high-water rollback
counts`
**Order:** plan, critical review, fix, implement. This doc is the plan and the review.

## What the code does

`components/qareen/src/core/hb_config.c`, `hb_config_init()`, four lines:

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    if (err != ESP_OK) return HB_ERR;

Two conditions reach one destructive branch, and the branch has no record and no reader. After it runs, `init`
returns `HB_OK` when the second attempt succeeds, so the caller cannot tell a device that opened its config from a
device that threw its config away.

What is in that partition, from the tree: the PIN (`hb_lock`), the grants and the scope token file path, the case id,
the AP secrets, and the per-case high-water rollback counts that Q369 closed and Q209 closed built. Losing the rollback counts is
the worst of them: they are the anti-replay floor, and a wipe that resets them is a wipe that re-opens a window the
product says it closed.

## The two conditions are not the same thing

- `ESP_ERR_NVS_NEW_VERSION_FOUND` means the partition holds a layout from a newer firmware than the one running. The
  data is not corrupt; it is newer. Erasing it is a downgrade that destroys the newer build's data, silently.
- `ESP_ERR_NVS_NO_FREE_PAGES` means the partition is full. Erasing is what the IDF example does, and it is still a
  destructive act on a device whose contents are the operator's case.

Neither one is a reason to erase without saying so, and neither one is the same repair as the other.

## The fix

1. `hb_config_init()` never erases. It returns a distinguishable result: `HB_ERR_FULL` for no free pages,
   `HB_ERR_VERSION` for a newer layout, `HB_ERR` for anything else. `hb_config.h` gains the two codes; nothing in
   the tree switches on `HB_ERR` in a way that would now mis-handle them, checked by reading every caller.
2. The partition is left exactly as it was found, so an operator with a newer build can go back to it, and a full
   partition can be read.
3. Erasing becomes an explicit, separate act: `hb_config_erase_all()`, already present as `hb_config_erase()`, stays
   the only path, and it gains the sentence in its header that says it destroys the PIN, the grants, the case id, the
   AP secrets and the rollback counts. Under the product's own rule a destructive act needs a confirmation, so its
   caller is a gated console or settings action, not a boot path. **Nothing calls it after this item** - that is the
   correct state and `check_reach` will hold it, the same way it holds the other built-and-unread values.
4. A full partition is a state the operator has to be able to see: the set paths already return `HB_ERR` when a write
   fails, and the surface that reports it is Q384 closed's job (the boot path discarding the result), not this row. Q383 closed's
   scope is the erase and the distinguishable result; the sentence on screen is Q384 closed's and this doc says so rather
   than quietly growing into it.

## What could go wrong with the fix

- A device that cannot open its config now boots with defaults *and* an error the boot path discards - that is
  today's behaviour for any `HB_ERR`, so the fix does not make it worse, and Q384 closed makes it visible.
- `hb_lock` writes the PIN through `hb_config_set_*`; on a full partition those writes now fail loudly instead of
  triggering a wipe. `hb_lock_clear` already discards write results, which is Q385 closed. Two rows meeting at the same
  function is expected; Q383 closed must not fix Q385 closed by accident, and the test below must not depend on it.
- No physical board: this is compile-verified and suite-verified only. The device build is the proof that the two new
  codes reach every caller, and no claim here says a real partition was left intact.

## The test, and the failing direction

`hb_config.c` is device-only today: no host suite links it and no NVS fake exists in `host/tests/`. The first piece
of this item is therefore a fake, `host/tests/stub_nvs.c`, which records the calls it receives and returns what the
suite tells it to:

- `nvs_flash_init()` returns `ESP_ERR_NVS_NEW_VERSION_FOUND` once, then `ESP_OK`.
- The fake records whether `nvs_flash_erase()` was called and whether any key was removed.

Then `host/tests/test_config_wipe.c`, four cases:

1. a version mismatch returns `HB_ERR_VERSION` and the fake records **no erase**;
2. a full partition returns `HB_ERR_FULL` and the fake records **no erase**;
3. a healthy partition returns `HB_OK` and opens the namespace;
4. `hb_config_erase()` is still the one path that erases, and it is called by nothing in the tree (a `check_reach`
   entry, not a test).

Failing direction: the pre-fix `hb_config_init` swapped into the suite, measured red on cases 1 and 2 with the fake
recording an erase and the return being `HB_OK`. That is the defect itself, not a synthetic input standing in for it.

## Order of work

1. `stub_nvs.c` + `test_config_wipe.c` with the pre-fix body, measured red (cases 1 and 2).
2. The two error codes, the init fix, the header sentences; suite green; the failing direction re-measured.
3. Device build, `make warn`, `check_stubs` (the fake gets its reasoned line), `check_reach`, `check_codes` (the two
   new codes must be in the code table if that check enumerates them), `check_queue`.
4. One commit, queue item closed, archive.

No frame: this row changes what a boot path returns and adds no sentence the operator reads. The sentence is Q384 closed's,
and when it lands it gets its frame from the commit it ships in.
