# Item 6: critical review of `ITEM-6-BOOTLINE.md`

Written against the plan as it stands at `a21b59d`, before any code. Five flaws, three of them in the plan's own
design; the plan is amended here rather than rewritten, so the record shows what was wrong with it.

## The plan's gate is a guard the build cannot trip

The plan adds `gen_build.py --check` to catch a stale checked-in header. But the plan also has every build regenerate
that header, so a stale header is a state neither build can produce: the check would be green forever and would read
as though the case were handled. That is the shape we deleted a row for earlier tonight. **Dropped.** The staleness
risk is removed by the generation running in both builds, and the thing worth asserting is the line, which the suite
asserts.

What replaces it is the honesty that a build with no git must fail: the generator exits non-zero when `git rev-parse`
fails, and both builds treat that as a build failure. A generator that writes `unknown` is a boot line that names no
image, which is the defect the row exists to remove.

## The generated header does not belong in the source tree

The plan puts `hb_build.h` in `src/core` and then worries about `.gitignore`. Two better facts settle it: a file in
the source tree that no commit produced is a file a reader will try to edit, and the host Makefile compiles a source
list from a glob, so a header appearing there is a dependency nothing declares.

**Amended:** the header is generated into each build's own output directory and added to that build's include path -
`${CMAKE_CURRENT_BINARY_DIR}/gen` for the component, `/tmp/hb-gen` for the host Makefile, which already passes its
own include flags. Nothing generated lands in the tree, so `.gitignore` is not part of this work and a fresh clone
needs nothing checked in.

The ordering hazard is real and is the review's main finding: a header generated during the same make invocation that
compiles against it is a race, and the host Makefile has one compile line for the whole suite list. **The generator
runs as a prerequisite of the compile rule, not as a shell line before it**, and the compile rule depends on it by
file path so make re-runs it when the hash changes. On the device side this is free: CMake's configure step runs
before anything compiles.

## The third check tested the RNG, not the line

The plan's check 3 compared one process's boot id to another's. That is a property of the id generator, and a suite
that boots once cannot see it; putting it in the boot-line suite would be a check of something the row is not about.
**Dropped.** What stays: the line's boot id equals the id the same process reads through `hb_boot_id()`, formatted the
same way the gate's records format it (`%08lx`), so a reader comparing a log line to a record can match them.

## Truncation, which the plan did not mention

`hb_log_entry_t.msg` is `HB_MSG_LEN` bytes. The boot line grows by a hash and a boot id - roughly 20 characters - and
a line that silently truncates loses exactly the two fields the row is about, on the boards with the longest board
ids. The suite's first two checks catch it, because a truncated line does not contain the hash. This is the reason the
check reads the line out of the ring rather than trusting the format string: the format string is not the line.

## `HB_COMMIT` and `HB_BUILD_COMMIT` are two sources for one fact

The plan leaves the harness's `HB_COMMIT` alone and asks the review to decide. **Decided:** they stay two, because they
are two different facts - `HB_COMMIT` is what the *harness process* was told it is running, `HB_BUILD_COMMIT` is what
the *binary* was compiled from - and the frame JSON records the first while the device's log records the second. What
must not happen is the harness reading the second and reporting it as the first, because then a frame could claim a
commit the binary under test was not built from. The harness keeps reading the environment; the render binary carries
the constant; and the two are compared by nothing, deliberately, because a check that forced them equal would fail on
every run of a binary built before the last commit - which is the ordinary case.

## The `-dirty` flag, and what it is the dirty state of

The plan says the line carries `-dirty` when `HB_BUILD_DIRTY` is 1. That is the build's dirty state, which is the fact
a report needs: an image built from a tree that was not a commit cannot be attributed to the commit alone. The frame
JSON's `dirty` is the harness's state at run time and is a different fact. Both are recorded, neither replaces the
other, and the boot line's field is named in the docs as the build's.

## What the amended plan is, in one paragraph

One generator, `host/tests/gen_build.py`, writing `hb_build.h` with `HB_BUILD_COMMIT` and `HB_BUILD_DIRTY` into each
build's output directory; the device's CMake configure step and the host Makefile's compile rule both run it as a
prerequisite and both fail when git is absent; `qareen.c`'s boot line gains `build <hash>[-dirty], boot <id>`;
`host/tests/test_boot_line.c` reads that line out of the ring and asserts it carries the constant the suite was
compiled against and the boot id the same process reads, which is also the assertion that catches truncation. Failing
direction: with the two fields removed from the format string, both checks fail.

## An ordering constraint found by landing the checker rule

The generated-include rule puts the generated directory on every device-compile line and defaults it to
`build/esp-idf/qareen/gen`, which exists only after a device build. `device-compile` is a gate, and the gates run before
`push.sh`'s device-build step, so on a fresh tree the directory is absent, the note is printed, and the first source that
includes a generated header fails to compile - the gate red for a reason that has nothing to do with the change.

So the wiring has to generate the header before the gate set runs, not only before the firmware compiles: the host
Makefile generates it as a prerequisite of the suite target, and the same rule must be a prerequisite of the `tests`
target's gate half. The alternative - pointing `QAREEN_GEN_INCLUDE` at the host's generated directory - would make the
gate compile against a header generated for a different build, which is the thing this item is about not doing.

## Where the lists are, since that is where the first attempt stopped

The host build's source list is `SRC_HB` in `host/render/Makefile` (lines 7-9). `src/ui/*.c` and `src/apps/*.c` are
wildcards there, but `src/core` is an explicit list, so a new core source is compiled by the device build and by nothing
on the host unless it is named: that is what broke `render` on the first attempt and took five gates with it.

Three edits, together, before anything else is attempted:

1. `host/render/Makefile`, `SRC_HB`: name `hb_bootid.c` and `hb_bootline.c`.
2. `components/qareen/CMakeLists.txt`, the `SRCS` argument: the same two.
3. `host/render/Makefile`: `GEN_DIR` generating into `build/esp-idf/qareen/gen` as a prerequisite of the `tests` target,
   plus `-I$(GEN_DIR)` in `TEST_INCS`.

`host-excluded.txt` is not touched: it lists sources that cannot compile on the host with a reason, and both of these can.
`srcset` will say so in its own words if a source ends up in the wrong one of the two lists.
