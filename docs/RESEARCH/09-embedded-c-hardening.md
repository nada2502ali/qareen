# 9. Hardening an embedded C codebase of this shape

Practical rules for the ESP32-S3 firmware: what to turn on in the build, what to ban in the code, how to fuzz a parser that runs on a microcontroller, and the review checklist that catches the bug classes that actually hit Bruce, Marauder, Ghost ESP and the Flipper forks.

Everything here is implementable without changing the RTOS, the language, or the architecture. Where a rule exists because of a specific bug in a specific project, the issue is cited.

Sources: ESP-IDF's fatal error and stack protection documentation ([ESP32-S3 fatal errors](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/fatal-errors.html)), Espressif's own guide to fuzzing IDF components on the host ([developer.espressif.com, 2026-01-07](https://developer.espressif.com/blog/2026/01/fuzzing/)), the LLVM libFuzzer documentation ([llvm.org](https://llvm.org/docs/LibFuzzer.html)), the SEI CERT C rules ([cmu-sei.github.io](https://cmu-sei.github.io/secure-coding-standards/sei-cert-c-coding-standard/rules/)), and MISRA C:2023 ([misra.org.uk](https://misra.org.uk/product/misra-c2023/)).

---

## 9.1 The constraint we are working inside

- One address space. No MMU protection between components, so a wild write can corrupt the kernel, the radio state, or the case database.
- 512 KB of internal SRAM on the S3 plus optional PSRAM, with radio buffers competing for it.
- FreeRTOS tasks with fixed stacks. A stack overflow is a reboot, not an exception you can catch.
- LVGL and vendor SDKs in the same binary, so our code is a minority of the code that runs.
- No exceptions, no RAII, no borrow checker. Discipline is the mechanism.

The goal is not "memory safe". It is "the bug classes that keep showing up in this exact product category stop showing up in ours".

---

## 9.2 Build gates

These go into `CMakeLists.txt` and `sdkconfig.defaults` and are checked in CI, not left to reviewers.

```cmake
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wall -Wextra -Werror
    -Wvla                       # a VLA sized from the wire is how Flipper #4485 happened
    -Wformat=2 -Wformat-security
    -Wshadow -Wpointer-arith
    -Wcast-align=strict
    -Wstrict-prototypes
    -Wmissing-prototypes
    -fstack-protector-strong
)
```

`[inferred]` `-Wconversion` is worth enabling on new components only, because retrofitting it to LVGL glue produces noise that gets suppressed wholesale.

Kconfig options that must be on in every build, with what they buy:

| Option | Effect | Cost |
| --- | --- | --- |
| `CONFIG_COMPILER_STACK_CHECK_MODE_STRONG` | GCC stack protector on functions with buffers | Small flash and cycle cost |
| `CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK` | Hardware watchpoint on the last 32 bytes of each task stack; triggers on context switch. The documentation notes it can fire up to 28 bytes early and does not catch every overflow | One watchpoint, some debug friction |
| `CONFIG_ESP_SYSTEM_HW_STACK_GUARD` `[verify]` | Hardware stack guard for the main task and interrupts | Verify the exact symbol for our IDF version |
| `CONFIG_ESP_MAIN_TASK_STACK_SIZE` raised above the default | The main task runs our init path | RAM |
| `CONFIG_LOG_DEFAULT_LEVEL` = warning in release | Log spam hides real errors | Losing info logs in the field |

A build that fails `-Werror` is not merged. A suppression needs a comment naming the reason and the reviewer who agreed.

---

## 9.3 Memory rules

1. **No variable-length arrays, anywhere.** The Type 4 Tag overflow on Flipper was a VLA sized by a 16-bit field from the tag ([#4485](https://github.com/flipperdevices/flipperzero-firmware/issues/4485)). `-Wvla -Werror` enforces this.
2. **No `alloca`.** Same reason, harder to see.
3. **No unbounded string functions.** `strcpy`, `strcat`, `sprintf`, `gets` are banned. `snprintf` with an explicit size and a truncation check is the replacement, and a truncation is an error, not a success.
4. **Lengths are carried, not inferred.** Every buffer that receives external data has a `len` parameter and a `cap`, and the callee validates `len <= cap` before writing.
5. **Checked arithmetic for every size computation.** `len * sizeof(elem)`, `off + len`, `count * width` all go through helpers that return an error on overflow. `calloc()` doing an unchecked multiplication is a real bug in a shipping RTOS core ([unleashed #1238](https://github.com/DarkFlippers/unleashed-firmware/issues/1238)).
6. **Ownership is written down.** Each buffer has one owner at a time, transfers are explicit, and the ownership rule is in a comment above the struct. The Marauder roadmap calls this ownership-swapped buffers and it is the right model ([#1624](https://github.com/justcallmekoko/ESP32Marauder/issues/1624)).
7. **Static allocation for anything that runs at boot.** UI objects, radio state, the event ring, the log ring. Dynamic allocation is for payloads and case data only.
8. **No allocation in an ISR or a driver callback.** Producers fill a pre-allocated buffer and hand it over.
9. **Arena per subsystem.** Each subsystem gets a fixed pool with a high-water mark reported, so "out of memory" becomes "the Wi-Fi subsystem used 41 KB of its 48 KB" instead of a crash.
10. **Poison on free in debug builds** (`0xA5`), plus a canary field in long-lived structs. Both catch the use-after-free that a real allocator hides.
11. **No packed structs for wire formats.** Serialise field by field with explicit widths and endianness. A packed struct that happens to match the wire is a bug waiting for a compiler change.
12. **No recursion over attacker-controlled depth.** TLV nesting, JSON, and ASN.1 get an explicit depth limit.

Helpers worth writing once and banning the raw forms:

```c
static inline bool hb_add_overflow(size_t a, size_t b, size_t *out) {
    return __builtin_add_overflow(a, b, out);
}
static inline bool hb_mul_overflow(size_t a, size_t b, size_t *out) {
    return __builtin_mul_overflow(a, b, out);
}

typedef struct { const uint8_t *p; size_t len; size_t off; } hb_rd_t;

static inline bool hb_rd_u8(hb_rd_t *r, uint8_t *v) {
    if (r->off + 1 > r->len) return false;
    *v = r->p[r->off++];
    return true;
}
static inline bool hb_rd_bytes(hb_rd_t *r, const uint8_t **p, size_t n) {
    if (n > r->len - r->off) return false;   /* subtraction, not addition: no overflow */
    *p = r->p + r->off; r->off += n;
    return true;
}
```

The `n > r->len - r->off` form is deliberate. `r->off + n > r->len` overflows on large `n`.

---

## 9.4 Concurrency rules

- **One writer per object.** If two tasks can write a struct, it needs a lock, and if it needs a lock it probably needs a queue instead.
- **Bounded queues only.** A queue with no depth limit is a memory leak with extra steps.
- **No blocking in a callback.** Defer to a worker through the event ring, which drops with a counter rather than growing ([Marauder #1622](https://github.com/justcallmekoko/ESP32Marauder/issues/1622)).
- **Every wait has a timeout.** A timeout that fires is an error to report, not a reason to loop. A storage CLI that gives up after one second is the opposite failure, an arbitrary timeout that breaks a legitimate operation ([flipperzero #4526](https://github.com/flipperdevices/flipperzero-firmware/issues/4526)); pick the timeout from the operation, and log it.
- **Watchdog policy per task.** Which tasks feed the watchdog, and what happens when one does not, is a design decision, not a default.
- **Cancellation is explicit.** A task that can be stopped has a cancellation point and cleans up its own resources. Unsubscribing from an event source must guarantee no callback runs afterwards, which is a bug Flipper had to fix twice ([#1236](https://github.com/DarkFlippers/unleashed-firmware/issues/1236), [#1241](https://github.com/DarkFlippers/unleashed-firmware/issues/1241)).

---

## 9.5 Error handling

- **Never abort on a recoverable condition.** `furi_check`-style asserts that fire on a valid contract turn a bug into a crash: Flipper's expansion service crashed an app that followed the documented `disable()` contract ([#4531](https://github.com/flipperdevices/flipperzero-firmware/issues/4531)).
- **Asserts are for programmer errors only**, and their message says which invariant was violated. Anything a user or a radio peer can trigger is an error path.
- **No silent failure.** A function that returns `void` and can fail is a bug. This is the same rule as the "assert the effect" lesson: Marauder's features reported success while doing nothing ([#1694](https://github.com/justcallmekoko/ESP32Marauder/issues/1694)).
- **Errors carry context**: an enum, the layer, and the input that caused it, in a form that fits one log line.
- **A degraded state is a state.** Out of memory, radio busy, storage full, clock unset: each has a defined behaviour and a user-visible message (`04-lessons.md` L22).

---

## 9.6 Parser hardening, per parser

Every parser that touches external bytes gets this checklist signed off, and the checklist lives next to the fuzz target.

| Check | Why |
| --- | --- |
| Declared length validated against the actual buffer before use | The single most common overflow |
| Hard maximum for the whole input and for each nested element | Turns a memory exhaustion into a clean rejection |
| Depth limit for nesting | Stack exhaustion |
| Unknown critical fields rejected, unknown optional fields skipped safely | Forward compatibility without guessing |
| Strings have an explicit length and are terminated by us, not by the input | The Bruce upload buffer was read as a C string without a terminator ([#3165](https://github.com/BruceDevices/firmware/pull/3165)) |
| Integers read with explicit width and endianness, then range-checked | Truncation and sign confusion |
| Counts are validated against remaining bytes before allocating | `count * size` overflow, and allocation bombs |
| Checksums are checked but never treated as authentication | CRC is not a signature (`05-...` section 5.9) |
| Every failure path frees what it allocated | The boring leak that becomes an OOM in the field |
| The parser is a pure function of `(bytes, len) -> struct`, with no HAL calls | This is what makes host fuzzing possible |
| A fuzz target exists and runs in CI | Otherwise the checklist is a wish |

---

## 9.7 Fuzzing an ESP32 target in CI

The trick, as Espressif's own guide puts it, is to fuzz on the host: compile the parser slice for the host with a small shim, and let the sanitizers do the work ([Espressif fuzzing guide](https://developer.espressif.com/blog/2026/01/fuzzing/)).

**Layout**

```
tests/fuzz/
  fuzz_sub_loader.c      # harness: takes bytes, calls the loader, asserts invariants
  fuzz_nfc_tlv.c
  fuzz_manifest.c
  corpus/sub/*.sub       # real captures, trimmed
  corpus/nfc/*.nfc
  CMakeLists.txt         # host build, ASan + UBSan, no ESP-IDF
```

**Harness shape**

```c
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > 64 * 1024) return 0;              /* our hard maximum */
    hb_sub_t sub;
    hb_err_t e = hb_sub_parse(data, size, &sub);
    if (e == HB_OK) {
        /* invariants: every field within bounds, no pointer outside data */
        assert(sub.symbol_count <= HB_SUB_MAX_SYMBOLS);
    }
    return 0;                                     /* leaks are checked by LSan */
}
```

**Pipeline**

1. **Per-PR smoke**: 60 seconds per target with libFuzzer on the stored corpus. A crash fails the build.
2. **Nightly**: 30 minutes per target with AFL++ or libFuzzer, corpus cached between runs, new coverage uploaded as artifacts.
3. **Sanitizers**: ASan and UBSan on the host build. LeakSanitizer catches the error-path leaks that never show up on the device until memory runs out.
4. **Corpus discipline**: every field bug we fix adds its reproducer to the corpus. Every capture format we support contributes seeds.
5. **Triage rule**: a crash on the device that came from external bytes gets a fuzz target before the fix, so the regression cannot come back.

`[inferred]` A useful side effect: making parsers pure functions forces the HAL boundary into the right place, which is the same boundary the plugin and app architecture needs.

---

## 9.8 Static analysis and the review checklist

**Tools**

- `clang-tidy` with `bugprone-*`, `cert-*`, `clang-analyzer-*`. Run on changed files in CI; a new finding blocks the merge.
- `cppcheck --enable=warning,style,performance,portability`.
- A banned-function grep (`strcpy`, `strcat`, `sprintf`, `alloca`, `gets`, `atoi`) that fails the build.
- `[inferred]` A MISRA C:2023 subset for new components only (directives that catch real bugs: no dynamic memory in critical paths, no implicit conversions, single point of exit, no recursion). Full compliance is a cost we cannot pay on a codebase that includes vendor SDKs.

**The review checklist**, written from the bugs in `02-comparative-teardown.md` rather than from a generic list. Each line names the failure it prevents.

1. Does any buffer size come from a field we did not validate? (Flipper #4485)
2. Is there a VLA or `alloca` in this diff? (same)
3. Does every `snprintf` check its return value for truncation? (Bruce #3165)
4. Are `off + len` and `count * size` computed with checked arithmetic? (Unleashed #1238)
5. If this writes a file, is it temp-plus-rename, and is the old file intact after a power cut? (Bruce #3103, Momentum #564)
6. If this allocates in a loop, what bounds the loop when the input is hostile?
7. Does this transmit path use an immutable frame, or can the frame change between selection and transmit? (Unleashed #1235)
8. If this reports success, what did it measure? (Marauder #1694)
9. Does this callback outlive the object it captures? (Unleashed #1236, #1241)
10. Does this error path free everything the happy path allocated?
11. Is the stack budget for this task documented, and does the high-water mark leave 30 percent headroom?
12. Does this code run in an ISR or a driver callback, and does it allocate or block? (Marauder #1622)
13. Are keys, PINs, or derived material logged anywhere, including in a debug build?
14. Does this parser have a fuzz target, and does the target run in CI?
15. Is the timeout here derived from the operation, or is it a magic number? (Flipper #4526)
16. If this fails at boot, does the device show a diagnostic or a black screen? (Marauder #1655, Bruce #3144)
17. Does this feature check that the hardware it needs is actually present? (Bruce #3148, Ghost #117)
18. Is this error recoverable, and if so, why does it abort? (Flipper #4531)
19. Does this write to flash or eFuse in an order that cannot be undone? (`05-...` section 5.6)
20. Does the UI string claim more than the code measured? (`07-...` section 7.1)

---

## 9.9 CI gates and the numbers they enforce

| Gate | Threshold | Why |
| --- | --- | --- |
| Warnings | zero, `-Werror` | A warning-free baseline is the only way new ones get noticed |
| Banned functions | zero occurrences | Cheap and absolute |
| VLAs | zero | Same |
| Fuzz smoke | no crash in 60 s per target | Catches regressions the same day |
| Stack watermark | at least 30 percent free per task, reported per build | Bruce's bootloop was a 4096-byte stack with a touch path that needed more ([#3099](https://github.com/BruceDevices/firmware/issues/3099)) |
| Heap high-water | under the per-subsystem budget, reported | Marauder's OOM class ([#567](https://github.com/Next-Flip/Momentum-Firmware/issues/567)) |
| Binary size | budget per app, reported | Forces the conversation before the flash fills |
| Unit tests | parsers, config, crypto wrappers | Unleashed's lesson: a suite that is not built and run rots ([#1199](https://github.com/DarkFlippers/unleashed-firmware/issues/1199), [#1206](https://github.com/DarkFlippers/unleashed-firmware/issues/1206)) |

---

## 9.10 What we are deliberately not doing

- **Full MISRA C:2023 compliance.** The vendor SDKs alone make it unattainable, and a rule set that is 80 percent suppressed teaches the team to ignore all of it.
- **Formal verification.** High value on a crypto core or a state machine, disproportionate on a UI-heavy firmware.
- **A rewrite in Rust.** `[inferred]` Rust on the ESP32-S3 is viable for new components through `esp-hal`, and it would remove whole bug classes, but it is an architecture decision, not a hardening step, and it does not fit "without changing the RTOS". Worth a spike on one new parser, not a rewrite.
- **Chasing every compiler warning class on legacy code.** Fix forward: new code meets the gates, old code gets hardened when it is touched, and the touch list is driven by the review checklist above.

---

## 9.11 A worked example: hardening the `.sub` loader

Starting point, which is roughly what the open-source projects ship:

```c
// before
bool sub_load(const char *path) {
    char buf[256];
    File f = open(path);
    while (fgets(buf, sizeof buf, f)) {     // no length check beyond 256
        if (!strncmp(buf, "Protocol:", 9)) strcpy(g_proto, buf + 10);  // overflow, no trim
        ...
    }
}
```

Hardened version, in the shape the checklist demands:

```c
typedef struct { char proto[16]; uint32_t freq; uint16_t te; uint32_t count; uint32_t *durations; } hb_sub_t;

hb_err_t hb_sub_parse(const uint8_t *data, size_t len, hb_sub_t *out);
```

- Pure function of bytes: no file I/O, no HAL. The caller reads the file into a bounded buffer (max 64 KB) and passes it in.
- Line scanning uses the bounded reader; every field is parsed with an explicit width and range check.
- `durations` is allocated once, after `count` is validated against the remaining bytes: `if (count > (len - off) / 4) return HB_E_MALFORMED;`
- Strings are copied with an explicit maximum and truncated only if the format says truncation is acceptable; otherwise it is an error.
- Unknown keys are skipped with a warning counter, not a silent ignore.
- On error, everything allocated is freed in one exit path.
- The fuzz target from 9.7 calls `hb_sub_parse` directly.

The measurable outcome: the loader can be fuzzed on a laptop at millions of executions per second, the same function runs on the device, and the review checklist items 1 to 3 and 14 are answered by construction rather than by inspection.
