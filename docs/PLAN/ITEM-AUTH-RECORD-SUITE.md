# Q22 closed: the authorisation record's failure branch, and the storage state that can reach it

State: plan, measured at `ea8dedf`. No code changed yet.

## What Q22 closed says today

`hb_app.c:163` writes the authorisation record before an offensive app starts, and `:166` refuses the
launch with `HB_ERR_STATE` when the write returns anything other than `HB_OK` or
`HB_ERR_ALREADY_RECORDED`. That is the rule, and `host/tests/check_auth_record.py` holds it: the
result is assigned, the refusal is the state code, and both happen before `s->app->start()`.

What the checker cannot do is show the branch being taken. It proves the code refuses; it cannot
produce a card that is present and refuses a write. `test_app_start.c` fakes `hb_evidence_write`
entirely, and the storage stub can only say "no card" (`stub_storage_set(false, ...)`) or "full card",
and both are refused before the write is attempted. So the refusal has never run anywhere.

## The state that is missing

A card that mounts, reports a healthy size, and then fails the write. That is the state a person meets
on a device with a corrupt FAT or a card that drops out mid-survey, and it is the only one that reaches
the branch Q22 closed is about.

## How the harness gets it

The stub already has a root the test controls (`HB_CARD_ROOT`). The mode points that root at a path
whose parent is a character device:

    /dev/null/hb-card-unwritable

`mkdir` and `fopen` under it fail with `ENOTDIR` - a real failure of a real call, not a stub returning a
fake error - while `hb_hal_storage_mounted()` still answers true and `hb_hal_storage_usage()` still
reports a card with room. So the code under test meets a card that is there and will not take a write.

Two entry points, one meaning: `stub_storage_fail_write(true)` for a suite that wants to say it in C,
and `HB_STORAGE_FAIL=write` for the render harness and for a run that wants it from the environment.
`hb_hal_host.c` honours the same variable so a scene can be rendered in the state if one is ever wanted.

The alternative - a stub function that returns an error without touching the filesystem - is rejected:
it would test the stub, not the writer, and the writer's own error paths (`fflush`, `fsync`, the rename,
the directory sync) are exactly what a real failing card exercises.

## The suite

`host/tests/test_auth_record.c`, linking the real `hb_app.c` and the real `hb_evidence.c` against
`stub_hal.c`, with `test_app_start.c`'s scaffolding for the device symbols:

1. With a working card: an offensive app launches, the record file exists in the case directory, the
   returned sha is 64 hex characters, and the app is RUNNING.
2. With the failing card: the launch returns `HB_ERR_STATE`, the app is STOPPED, the start hook did not
   run, and the log carries "authorisation record not written".
3. A duplicate record is not a refusal: with a fixed clock and the same scope, the second launch's write
   returns `HB_ERR_ALREADY_RECORDED` and the app starts anyway, because the record for those bytes
   exists.

The red direction first: run the suite against the tree as it stands, with the stub mode present but
the `:166` branch removed (`if (wr != HB_OK && wr != HB_ERR_ALREADY_RECORDED)` deleted), and the launch
must start the app with no record. Then restore and the suite goes green.

## What this does not prove

Nothing here says the device's FAT fails the way `/dev/null`'s children do. It says the code's refusal
runs, and it names the state that reaches it. The device measurement stays where it was: a real card,
a real power cut, and a number in Q279's row.
