# Item 6: a log line carrying the build hash and the boot id

Row 6 of the queue. Written before any code, as the process requires; the critical review is the next step and is a
separate document.

## The requirement

A log copied off a device must say which image produced it and which boot it came from. Today it says neither: a
field report is a file of lines that cannot be tied to a build, so two reports from two images read the same, and a
line that only appears after a reboot cannot be told from one that only appears after a flash.

## What exists

- `hb_boot_id()` in `hb_sys.h`: a per-boot identity, already in the gate's records (`hb_gate.c:168`) and in the
  evidence line (`hb_app.c:140`). Nothing in the log carries it.
- `HB_FW_VERSION` in `hb_versions.h`: a hand-written version, not an image identity. Two builds of `0.4.0-dev` are
  different images.
- The boot line in `qareen.c:51`: `HB_LOGI("boot", "board %s profile %s, %u applications", ...)`. This is the line a
  reader finds first and the one that should carry both facts.
- A commit hash reaches the *host harness* only, through `HB_COMMIT` in the environment (`main_render.c:611`), and the
  frame JSON records it. The firmware has no hash at all, which is the gap: the harness knows what it drew, the device
  does not know what it is running.

## The design

The hash is generated into a header at build time, never typed and never checked in.

- `host/tests/gen_build.py` writes `components/qareen/src/core/hb_build.h` with `HB_BUILD_COMMIT` (from
  `git rev-parse --short HEAD`) and `HB_BUILD_DIRTY` (1 when `git status --porcelain` is non-empty at build time).
  It writes the file only when the content changes, so a rebuild does not churn timestamps.
- The device build runs it from `components/qareen/CMakeLists.txt` with `execute_process` before the component is
  registered, and adds `src/core` to the include path as it already does.
- The host build runs it from `host/render/Makefile` before compiling anything that includes it, so the suites and the
  firmware read the same constant from the same generator.
- A gate, `gen_build.py --check`, regenerates in memory and refuses when the header on disk disagrees with HEAD, which
  is what stops a stale header from shipping: a header that is checked in and never regenerated is a constant that
  lies, and it lies in the one field a report is attributed by.

The boot line becomes:

```
board <id> profile <name>, <n> applications, build <hash><-dirty>, boot <boot_id>
```

with `-dirty` present only when `HB_BUILD_DIRTY` is 1. A dirty build says so on the device as the frame JSON already
says it on the host: a hash that names a commit the running image does not match is worse than no hash.

## Why not the alternatives

- **A hand-written constant in `hb_versions.h`.** It is what `HB_FW_VERSION` is, and it drifts the first time a commit
  lands without a bump. The point of the line is attribution, so a value a person maintains is the wrong kind.
- **An environment variable on the device.** There is no environment on the device. `HB_COMMIT` works for the harness
  because the harness is a process; the firmware is an image.
- **Reading the hash from the update manifest at boot.** The manifest describes the image the device *accepted*, not
  the image *running*, and a device can run an image the manifest no longer describes. It is also absent on a bench
  image flashed directly.

## The check, and how it fails first

`host/tests/test_boot_line.c` runs the boot path the way `qareen_start` does, reads the ring's boot line, and asserts:

1. it carries `HB_BUILD_COMMIT`, the same constant the suite was compiled against;
2. it carries `hb_boot_id()` formatted `%08lx`, the same value the gate records carry;
3. the two boots of one process are distinguishable: a second `hb_boot_id()` read is the same value, and a fresh
   process (the suite's second run) is a different one - asserted by comparing the formatted line against the id the
   suite reads itself, not by assuming it changes.

Failing direction, shown first: with the two fields removed from the format string, all three checks fail. That is a
mutation of the line itself, not of a copy of it.

## Risks and what the review must settle

- **A generated file in the source tree.** It must be in `.gitignore`, or the gate will fail on the header a build just
  wrote whenever the commit changes without a rebuild. Alternative: generate into the build directory and add it to
  the include path. The review should pick one and say why, because both work and the difference is what a fresh clone
  sees.
- **`git` absent from the build environment.** The generator must fail loudly rather than write `unknown`, since
  `unknown` is exactly the attribution the row exists to remove.
- **The harness's `HB_COMMIT`.** It stays as it is (the frame JSON's own field), but the review should decide whether it
  must equal `HB_BUILD_COMMIT` or whether two sources for one fact is the defect to remove.
