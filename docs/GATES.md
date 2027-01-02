# What a passing run looks like

Written after the tests gate lied for nine commits. Two independent errors hid each other:
`check_tests.py` counted the list of suites rather than the run, and `make tests` stopped at the
first suite that did not build. Either alone would have shown something wrong; together they
produced a line that read as coverage. Neither could see the other, which is why the fix is
both - a runner that runs everything and counts what ran, and a counter that says what it
counted.

The rule that follows: quote the **last line the gate itself prints** and its **exit code**.
(make adds its own `Leaving directory` line after that; it is not the gate's.) A filtered
grep cannot show a failure, because the failure is the line that was filtered out. Every
command below is run from the repository root unless it says otherwise.

The numbers in this table move whenever the tree grows, so a row cannot be used as a check by
comparing its number: the only part of a row that can be trusted to hold is its shape. What a reader
compares is the shape and the exit code; what this document promises is that the command produces that
shape, and a command that does not is the failure this table exists to make visible.

| gate | command | exit | last line the gate prints on a pass |
| --- | --- | --- | --- |
| device build | `. ~/esp-idf/export.sh && idf.py -B build build` | 0 | `Project build complete.` and no line containing `error:` |
| host tests | `make -C host/render vendor && make -C host/render tests` | 0 | `tests: 103 of 103 suites ran, 0 failed, 0 skipped`, then `tests: 1 excluded: Q669 evidence-completeness, RED` |
| application layer | `make -C host/render applayer` | 0 | `applayer: 5 cases, 22 checks, 0 failed` |
| action bars | `sh host/render/check_bars.sh` | 0 | `bars: N pages on M boards, 0 refused, K skipped: <boards>` - every app page on every board with a panel size, and a page the harness refuses a frame for is a failure here (Q537) |
| render sweep | `make -C host/render sweep` | 0 | `sweep: N frames, 0 failed (render built <time>, newest source <path>)` - and, when a manifest declares no panel size, `(skipped: <board> - no panel size in the manifest)` - the count must match the frames the run rendered, and the two times must bracket the sources under review |
| page table | `QAREEN_ROOT=. python3 host/tests/check_apps_fit.py` | 0 | `check_apps_fit: N page(s) registered against a table of M; K slot(s) spare` - it reads the registration list in apps_registry.c and HB_MAX_APPS in hb_types.h, the two places the numbers are written, and names the page that would not fit when the list is longer than the table. A9: the table was full at 24 and the twenty-fifth registration was refused with out of memory and dropped, so two scenes drew a page that was not in the build and nothing said so; the gate is the sentence that would have said so |
| caller gate | `make -C host/render callers` | 0 | `check_callers: N non-static definitions, N on the baseline, none new` - the counts move with every file that lands, so the row asserts the invariant (`none new`), not the number |
| | | | The gate counts a caller only in the device tree or `host/render`, not in `host/tests` - so a function exercised by a suite and called by no shipping code is an orphan to this gate, which is the right answer for code that is meant to ship and the wrong one for an API that lands a commit before its caller. The record layer and the container sat on the baseline for exactly that reason; the line that removes them is the commit that gives them a shipping caller, not a wider search. |
| buffer warning gate | `make -C host/render warn` | 0 | `warn: N sources fit their buffers` - N moves with the source count, so the row asserts that every source fits, not how many there are. This is a gate that has to run, not a compiler warning somebody might read: on 2026-12-21 a truncation had been on main since before `f6b5f5f3` and no run had reached it, and the sentence it truncated was the one that tells a person what to do next - the part after "needs a scope". A message cut off at the point where it says what to do survives every test and every frame, because nothing asserts on the end of a sentence |
| verdicts | `make -C host/render verdicts` | 0 | `check_verdicts: N of the last N commit(s) on <repo> carry a device-build verdict` - it reads each commit's own check-runs and requires a `device-build` job that concluded with success or failure. Not "a run exists": the commit that started this had one check run on it, named `deploy`, which says nothing about whether the firmware compiles. It needs a token this box does not carry: `GITHUB_TOKEN` (or `GH_TOKEN`) and `GITHUB_REPOSITORY` in the environment. Without one it prints `NOT RUN` and exits 2: locally that is UNRUN beside a passing run (a machine without a credential has made no claim about CI), and in CI it is FAILED, because the token is there by construction and its absence is a broken workflow. So the UNRUN beside a local run is the gate saying what it could not do, not a red anybody has to chase. The rule the bucket serves is in the runner: UNRUN is for a capability this machine does not have, FAILED for a capability this run was supposed to have. It exists because on 2026-12-12 five pushes left four commits with no gates verdict and nothing said so - the only verdicts the repository had that evening were `deploy`, about the site, while the firmware had none |
| refusal drawn | `make -C host/render refusal-drawn` | 0 | `check_refusal_drawn: N refusal sites, every one draws its refusal` - the sites are the functions that offer a token install or a trust decision, and a bare log line does not count as drawing it (Q352). Item 9b's widening to the settings page and the console is not in it yet: the enclosing-function detector misattributes 7 of the 12 sites the wider list finds, so the wider list would be a red gate over the wrong functions |
| repo graph | `make -C host/render graph` | 0 | `graph: two runs identical, <sha> graph.json, artifacts copied` |
| error codes | `make -C host/render codes` | 0 | `check_codes: N HB_ERR_* values, all distinct; hb_result_name names every code, and the console has an arm for every chain code` |
| board selection | `make -C host/render board-manifest` | 0 | `check_board_manifest: N boards agree across main/Kconfig.projbuild, components/qareen/boards/manifests and hb_manifest_gen.c (default <board>, safe index N)` - the board count and the two names move with the board list, so the row asserts that every list agrees, not how many boards there are. It compares membership only: the bits each board carries are held by `board-one-table` below |
| one board table | `make -C host/render board-one-table` | 0 | `check_board_one_table: one table - N boards, every capability set read from the generated manifest table, and no C file pairs a board id with a device mask` - the harness used to answer a board's capabilities from its own `s_host[]`, which had drifted from the manifests in four of six rows while the membership check above was green (Q343). The gate's selftest plants a drifted row, a capability answer that does not come from the table, and a harness that no longer stops on an unknown board, and requires each to be refused by name |
| probe mask | `make -C host/render probe-mask` | 0 | `check_probe_mask: N masked device(s) - <bits> - every one has a probe that can set it, and the CC1101 read asks the board's claim before it reads a register at the radio's chip select` - a bit in `HB_DEV_PROBE_MASK` with no probe behind it is a board that can never confirm itself, which is the T-Deck: it claims an SX1262, nothing probed an SX1262, and every boot fell to the safe profile and drew nothing. The selftest plants a masked device with no probe and a radio probe that does not ask the claim, and requires each to be refused by name |
| cited paths | `python3 host/tests/check_doc_paths.py` | 0 | `check_doc_paths: N path(s) cited across M document(s), 0 unresolved` - every path the queue and this document cite inside backticks has to exist **and** be tracked by git. A file that exists in one working tree and not in git is a citation a reader of the repository cannot follow: `6a37803f` removed the plan notes and added the `docs/PLAN/*` ignore rule, and twelve queue items and the queue's own header went on citing twelve documents that were nowhere, for weeks, because a path in backticks looks exactly like a path that works. Written before the sweep it would have caught them: 14 unresolved of 49 on the queue as it stood at `f6b5f5f3` |

The counts move when the tree grows; the shape does not. A run that prints `tests: 11 of 15
suites ran, 4 failed` and exits 2 is a failure even though it contains a plausible number, and
that is exactly the line this gate used to print without the second half.

A cold device build from a fresh unpack takes longer than a single command window allows; it
is run in two calls, and the second call finishes it. A warm build is about twenty seconds.

## The repo graph is the last step before a push

`make -C host/render graph` runs host/tools/graph/regen.sh, which: checks joern 4.0.703, a JDK 17
and graphify 0.9.110 (exits 2 with the install recipe and names each missing one); refuses a
pipeline that calls `graphify extract`, the non-deterministic path; archives the tip with the
same exclusions the auditor's archive uses, defined once in make-archive.sh; keeps only
components/, host/ and tools/ from that archive; runs the pipeline twice in differently
named workdirs and fails unless the five artifacts are byte-identical; fails when joern parsed
fewer than 60% of the tracked .c files; then copies graph.json, merged.json, features.json and
FEATURES.md into graphify-out/.

Scope: docs/ and .github/ are out of the CPG, tools/ stays in. On the full tree 715 of 3897 nodes
were docs/ and 97 .github/, all leaves with no call edges, and who-calls-what is the reason the
graph exists. The feature layer is identical either way (16 features, 177 uses, 0 unmatched), so
the map's meaning does not depend on the prose. The cost is real and it belongs beside the
decision: a design question - why does this file exist - still means reading docs/, because the
graph no longer holds them.

Coverage: joern drops a .c file it cannot parse and says nothing. On 116db38 that was 37 of 119,
every file under host/tests/ plus the six font data files and hb_manifest_gen.c, so joern's
caller lists never include a test caller. The run fails under a 60% floor and prints the count
both ways, so the map cannot lose a third of the tree without saying so. Joern is authoritative
for the files it parsed, not for the tree; callers.sh prints where joern and graphify disagree
rather than trusting either one.

It installs nothing. On this box the toolchain is not provisioned, so the target exits 2 and
names joern 4.0.703, JDK 17 (the box has 11) and graphify 0.9.110. Until it is provisioned every
push leaves the graph describing an older tree - which is now a state the gate reports out loud
rather than a state nobody can see.

## The evidence chain's rollback detection has a boundary

`hb_evidence_verify` catches a card put back on its own: a deleted case directory, a deleted chain
state, a shortened index, an older chain file restored beside the index. It does not catch a
consistent-pair restore, where the chain, the index, the artifacts and the count in NVS are all put
back to a point at which they agreed, because every value it compares lives on flash and the restore
moves them together. That is a limit of the check, not a gap in it. What the device has, what it
would take to close it, and why none of that is built is in docs/ROLLBACK.md, and the same sentence
sits beside the comparison in hb_evidence.c so a reader of the code meets it there too.

## Two rules that name three defects in three files

Written after Q185 closed, Q219 and Q222, each of which added a field or a comparison that looked finished.

- Every fix that adds a field adds a value some reader must distinguish from the others. A field whose
  values all mean the same thing to every reader is a field nobody reads.
- Every fix that adds a comparison adds a state the comparison cannot separate. `free_kb` could not
  separate "the card is full" from "the card was not read" until -1 existed; the record could not
  separate a first write of a token from a swapped one until the digest was there.

## A rule that is not in the tree yet, and why (E2)

check_layout.py can only say nothing clips, because below-the-fold content is legitimate in a vertical
scroller. So a green sweep is a statement about geometry, not about what a person sees. An E2 rule was
written and run against 3058bbe, naming rows that must be visible in the first window; it failed, and
the failure is the proof it can fail:

- t-display-s3 app-mission: 'Evidence case' sits at y 569-584, 'Artifacts this session' at 607-638,
  'Out of scope blocked' at 515-546, in a window that ends at 320.
- t-deck app-mission: 'Evidence case' at y 361-376 in a window that ends at 240. The frame that
  reported this for safe-s3 was a t-deck frame under safe-s3's name (Q232): safe-s3 has no panel in its
  manifest, so it has never rendered, and the sweep now says so instead of substituting one.
- cardputer: the same rows are not rendered on the page at all.

It is not in the tree because a rule that fails on every board would have made the sweep red for the
whole time the layout fix takes, and a red gate everyone learns to ignore is worse than a missing one.
It lands in the same commit as the layout change that satisfies it.

## A frame is bound to a board, and the dump is a snapshot (Q235, Q236 closed, Q237 closed)

Three defects, one commit, because each one hid the next.

**The report had no board in it.** `check_layout.py` read `w` and `h` out of the report and asserted
against them, and nothing compared those numbers with the board the sweep asked for. A board added to a
manifest and not to the capability table rendered t-deck frames under its own name and passed every rule.
The report now carries `board`, and `check_layout.py --board <id>` compares the frame's size with
`components/qareen/boards/manifests/<id>.json`, fails a manifest that declares no panel, and fails a
report whose `board` disagrees with the one the sweep asked for. `sweep.sh` and the `layout` target pass
`--board` on every frame.

Four runs, the same cardputer frame, are the evidence that the rule can fail:

| asked for | result |
| --- | --- |
| `cardputer` | exit 0 |
| `t-deck` | B2: frame is 240x135 but board declares 320x240; the report names cardputer |
| `safe-s3` | B1: declares no panel (0x0) - a frame for a board with no panel is a frame for some other board |
| `t-watch-s3` (no manifest) | B1: no readable manifest, so the frame is bound to no panel |

**The capability guard tested nothing.** `if (cap && cap->width && cap->height)` could not separate any
case it was written for, because every row in the table carries a size. It is now a refusal: a profile
with no panel exits 2 with "there is no frame to draw" instead of falling through to the default size and
rendering another board's page.

**The dump was a participant in layout.** Reading a widget's coordinates forces LVGL to flush the tree,
so a report field that measured the mission body changed the frames it was measuring: eight T3 failures
appeared on the wifi page with the field in and vanished with it out. The cause was not the field. The
dump ran mid-build, and any read re-timed the remaining widgets. One `lv_obj_update_layout()` on the
active screen before anything is measured makes the dump a snapshot of a settled tree.

The A/B that settles it, same binary, one variable: the probe read (`HB_DUMP_COORDS=1`) versus no read,
over all 43 frames of the sweep. **0 frames differ.** Before the flush, the same read changed the wifi
frames and failed the sweep. So the field was innocent and the harness was measuring a tree it was still
laying out.

## What runs where, and what a green local run does not cover

Every gate in the table above is run locally before every push, and the numbers in a report come from
that run. CI is not a second opinion on it: it was spending runner minutes re-running what had already
run, on every push, and the budget for that is finite - 2000 minutes went in a day of commits.

So the triggers are now:

| workflow | fires on | why |
| --- | --- | --- |
| `build.yml` | a `v*` tag, or on request | the ESP-IDF container is the most expensive run here, and a build on every commit buys nothing the local build did not already prove |
| `gates.yml` | on request | see below: it duplicates the local run, except for two things |
| `code-graph.yml` | on request | it was spending a runner to keep a graph current that was already stale, and committing that staleness back |
| `pages.yml` | a `v*` tag, or on request | the flasher does not change between commits |

**What that costs, stated rather than implied.** CBMC and the fuzzers were recorded here as gates only
the runner could do, "because they need packages this development box does not have". That was wrong about
CBMC and about mutation: both run locally now, without root, and the section below says how. It is still
true of the fuzzers, which need clang. The number this paragraph was written from is worth keeping. With `gates.yml`
on dispatch they no longer run on every commit: they run when someone asks for them. A green local run
says nothing about either, and no report may imply it does. When a change touches the gate, the token
verifier, the fill, the record writer or any parser that has a CBMC harness, dispatch `gates.yml` and
quote its line.

The rule that survives unchanged: local gates before every push, and the report carries their last
lines and exit codes.

## The target build is a gate (2026-12-08)

`build.yml` was the only place a firmware image was ever produced, and it has not run since the account's
billing stopped. On 2026-12-08 the same invocation was run locally for the first time in this project's
recent history and the firmware **did not build**: two `-Werror=format-truncation` errors in
`components/qareen/src/apps/app_files.c`, where a 255-byte name was written into a 64-byte buffer, which
also meant a long filename lost the extension the function exists to keep. Every other object in the tree
compiled. After the fix, `qareen.bin` is 1,657,584 bytes in a 6,291,456-byte app partition.

The build is a required local gate from now on, with the invocation `build.yml` uses so there is one
command and not two dialects of it:

    . $IDF_PATH/export.sh
    idf.py -B build build

against the committed `sdkconfig` (`CONFIG_IDF_TARGET="esp32s3"`), with ESP-IDF v5.5.6 (here:
xtensa-esp-elf-gcc 14.2.0). Cost: about 4 minutes cold on one core, 15 seconds incremental.

**Why no host gate could see it, which is the part worth remembering.** `host/render/Makefile` does compile
`app_files.c`, and `check_srcset.py` already fails when a source is neither compiled by the host nor excluded
with a reason. The hole was the compiler: with the pre-fix file restored, `make warn` still passed all 59
sources. Host gcc 11.4 does not perform the format-truncation analysis that xtensa gcc 14.2 does on that
inlined call. A host gate cannot stand in for the target compiler, and a check whose instrument is weaker
than the thing it is checking is a check that reports green.

## Four gates were red, and each for its own reason (2026-12-08)

Every gate below was believed to be running. Each was run locally for the first time since Actions stopped
and each failed for a reason that was in the gate itself, not in the code it measures.

| gate | what was wrong | state |
| --- | --- | --- |
| target build | `app_files.c` buffer too small; no local gate had the compiler that could see it | fixed, `e1b9a63`; now a required gate |
| `make warn` | red at HEAD: `hb_console.c` called `vTaskDelay` directly and the host FreeRTOS stub declares none, so the console failed on a declaration the device build got free | fixed, `b030fd6`: the platform owns the wait (`hb_sys_delay_ms`) |
| `make callers` | red at HEAD: one baseline entry had gained a caller and three functions had none | fixed, `36d6548`: one pruned, three recorded with what closes them |
| CBMC | three defects in the job itself: `-I../../components/...` from `host/tests/cbmc` resolves to `host/components`; the fill step never had `interfaces/` or `boards/`; `--unwind 12` was a number picked once, and the claim table has grown past it | `host/tests/cbmc/run.sh`, which derives the bound from the table (30 claims, unwind 32). 6 of 7 proofs in the expected direction |
| mutation | the harness could not build: no `interfaces/` on its include path, reported as "the suite does not build against the baseline", which reads like a broken suite | fixed; real numbers: `hb_gate.h` 6 of 6 killed, `hb_token.c` 10 of 34, 24 survivors all in the refusal text |
| fuzz | needs clang (`-fsanitize=fuzzer,address,undefined`); gcc cannot produce it | **suspended**, reason above. Not counted as green anywhere |

CBMC runs locally without root: the upstream `ubuntu-22.04` release `.deb` unpacked with `dpkg-deb -x`.
Mutation needs `pip3 install --user universalmutator`. Neither needs the runner.

`fill_proof` is the one CBMC proof still failing, and it is not a stub problem: with its stubs brought back
into line with the headers it now fails on three real questions - an unwinding assertion in `hb_claim_by_id`,
an arithmetic overflow on `t.not_after - now` in `hb_scope_install_token`, and a `vsnprintf` unwinding
assertion. It is a queue item, not a line in a report.

## No gate here can see the next billing stop

The credential this repository is pushed with is a repo-scoped SSH deploy key with write access. It cannot
read Actions. So a run that never started because of billing is invisible to every gate in this file and to
every report that quotes them: the only observer who can see it is a person looking at the Actions page. The
mitigation is not a gate, it is the rule that no report may imply a runner-only gate ran - and now that CBMC
and mutation run locally, the list of runner-only gates is one item long: the fuzzers.

## A push can fail once and then succeed, and that is not a key problem

On 2026-12-21 a push answered `git@github.com: Permission denied (publickey).` and the same command with the same key
succeeded on a plain retry a minute later; the remote took the commits. So a single `Permission denied (publickey)` is
not evidence that the deploy key is wrong or gone. Retry once before investigating, and if it fails again, `ssh -v`
shows which key was offered and whether the server accepted it - the line to look for is `Server accepts key`, which
distinguishes a server-side refusal from a key that is fine and a connection that was not.

The two halves of the same flake fail separately, which is the part that misleads: on the same key and within a minute,
`git push` succeeded while `git ls-remote` on the same remote was refused with the same `Permission denied (publickey)`.
So a refused read is not evidence that the push did not land. The check that works is the push's own answer - `Everything
up-to-date` while local `git rev-parse HEAD` names the commit you meant to send - and a non-quiet push prints the
`<old>..<new>` line when it does move the branch.

## A negative control must assert the refusal, not the quiet

The frame check handed the comparing script `--update` in its manifest-path parameter to prove the script cannot write,
then looked at the real baseline, found it unchanged and reported "the comparing script writes nothing even when handed
--update". The script had written a whole manifest into a file named `--update`, because that parameter is a path and
the flag was never read as a flag. The control passed for weeks on the accident it exists to catch, and it would have
kept passing through every future version of that script.

"Nothing changed over there" is not the assertion. The assertion is that the thing was refused: a non-zero exit, a
message naming what was refused, the state unchanged, and nothing created at the name it was handed. Written that way
the control goes red on the old script - 19 checks, 3 failed - and green on the fixed one.

## No state change without a record

An action that changes persistent state either goes through the gate, or it is recorded ungated with a fixed
reason that says why no scope applies. `host/tests/check_records.py` is the rule as a check: for every call
to one of seven state-changing functions it finds the enclosing function and asks whether that function
reaches a record path. The number to remember is the first one it printed: **13 of 15 state-changing calls
were silent**. The post-cleanup 4 of 4 flatters us by comparison; two of those four are recorded with a
reason in `host/tests/records-baseline.txt`, which is a ratchet, not a hiding place.

## `make boardgen`: the generated table cannot be hand-edited (2026-12-08)

`components/qareen/boards/hb_manifest_gen.c` is generated from the manifests by `tools/boardgen.py`, and its
own header says a diff means somebody edited it by hand. Somebody had: `kb_sel` read `{ 11, 9, 8 }` where the
generator produces `{ 8, 9, 11 }`. `make boardgen` regenerates in memory and diffs, so the next hand edit fails
here instead of surviving into an image.

The same run generates the board selector, because the hand-written one had every branch on the wrong board.
The table is in the alphabetical order of the manifest file names, and the dash in `t-embed-cc1101.json` sorts
below the dot in `t-embed.json`, so `t-embed-cc1101` is the fifth row and `t-embed` the sixth - and the chain
was written as though `t-embed` came last. The shipped configuration built the Cardputer profile on a T-Embed
CC1101, and `HB_BOARD_SAFE_S3`, the one option whose purpose is "no panel, no radios", had no branch at all.
`host/tests/test_board_order.c` reads the options out of `main/Kconfig.projbuild` and resolves every one
through the generated selector, so a missing branch fails a test rather than becoming a wrong board at boot.

## A capability marked BUILT has to be named by a test (2026-12-08)

Two rows in the claim table were wrong in the same way and no gate saw either: NFC
(C14) is marked BUILT and the function behind it is a stub, and CSI (C26) is marked
BUILT and CSI is switched off in the board configuration. Both were found by reading
the code, which is not a gate.

`host/tests/check_caps.py` reads `components/qareen/src/core/hb_claims.h`, takes every
row whose decision is `HB_DEC_BUILT`, and requires the claim id to appear in a host
suite as a quoted token (`"C16"`) or a `caps: C16` marker. A bare substring does not
count: `C10` sits inside `MC100` and inside prose about a register row, and a first
draft of the gate passed a row on exactly that. A row with no test needs a line in
`host/tests/caps-unbacked.txt` with the reason, and that file is a debt list - the
line is deleted when the suite names the id, not renewed.

The count on the day it went in: 17 rows are BUILT, none of them is named by a suite,
and all 17 carry a line. The suites that would name them already exist - evidence,
log, console, detect, pins - so the debt is real and closable.

The file carries its own ratchet, `# ceiling: N`, because a debt list becomes an
exemption list the moment it can grow. A new BUILT row that arrives with a line
instead of a test pushes the count past the ceiling and fails. A line deleted
without lowering the ceiling fails too, so the number in the file is the number of
debts and never a standing allowance. Both directions are measured: adding a line
under a planted row prints "18 unbacked claims, ceiling is 17: the debt list may
only shrink", and leaving the ceiling at 18 with 17 lines prints "lower it to 17
in the same commit".

## Hollowing a tree: how a checker that reads nothing is found (2026-12-08)

A checker can pass because the tree is right or because the checker read nothing, and the second looks exactly
like the first. The way to tell them apart is to hollow the tree: copy it, empty the subject
(`components/qareen/src`, `main/`, the board manifests), and run each checker inside the copy so that its root
resolves to the hollow one. A checker that exits 0 there is reading nothing, whatever its output says.

Measured this way at `b9de460` on 2026-12-08: of the 50 checkers in `host/tests` and `host/render` that the tree
then held, 4 pass with their subject deleted - `check_timefmt`, `check_records`, `check_removed`, `check_empty`
(Q499) - and 25 derive their root from `__file__` and never read `QAREEN_ROOT`, so copying the tree is the only
way to aim them at another one (Q500). Pointing `QAREEN_ROOT` at an empty directory is not enough for those 25:
they read the real tree through `__file__` and pass, which is how a first pass over the same 50 overstated the
class by more than a factor of four.

The rule that makes it fail is already in the tree three times: a zero subject count is a failure that names the
root it walked. `check_console.py` ("the dispatch yielded no commands - the parse is wrong, not the console"),
`check_release.py` ("no app starts a task - the parse is wrong, not the product") and `check_ungated.py` ("no
ungated record sites found - an empty set is not a pass") all say it; the four above do not yet.

The same rule covers a flag set. `check_device_compile.py` compiles the device-only sources with a committed
flag set, and until Q503 that flag set was one machine's absolute paths: on any other machine the gate failed
two dozen times on headers that were not there, which is the gate reporting on the machine and not on the code.
The flags now carry `@ROOT@` and `@IDF@`, the reader substitutes its own tree and `QAREEN_IDF_PATH` or
`IDF_PATH`, and it fails with one sentence - before compiling - when a token cannot be resolved. A red that
cannot be told apart from a missing tree is not a measurement of the tree.

## A render-side gate cannot be green before the commit that introduces it (2026-12-09)

Measured at `6547083`, when the boot picture landed with its own gate. `bootanim-check` ran red on both panels
with exit 3 from `check_binary_is_fresh()` in `main_render.c`, which refuses a binary whose sources are newer
than it, and refuses again when the binary is newer than every source but was built from a tree that is not the
commit - the companion hole, where a picture is rendered from a working tree the commit does not contain.

The gate was right both times. The consequence for anyone integrating a drop: a drop that ships a render-side
check cannot be verified before it is committed, because the check refuses the state a pre-commit run is in.

So the recipe for such a drop is: commit it, run the gate, and fix forward if it is red. Never amend the commit
to make a gate pass, and never report a pre-commit run as the verification - a green there is either a stale
binary or a clean-tree accident, and the second is the one that ships.

## device-build is the pre-push set, and nothing is pushed with it unrun (2026-12-09)

Measured at `f7ff585`. The fast set was 31 of 31 green on a tree that had not compiled for the ESP32 since
`6547083`: `hb_bootpic_px.h` initialised 1,500 rows with one flat list, which gcc accepts and the Xtensa
compiler rejects under `-Werror=all` with `missing-braces`. No gate in that set used the target compiler, so
the set could not have known. A green there was a statement about the host and nothing about the chip.

The fix is not to add device-build to the gate set, which would trade a gate loop for a build inside it. It
is a second set with one member:

- **pre-push**: `device-build` (`host/tests/device_build.sh`), and nothing is pushed until it passes.

`device-build` is a build, not a flash: it sources the ESP-IDF environment, runs `idf.py -B build build`,
requires exit 0 and no line containing `error:`, and reports `build/qareen.bin`'s size. It needs no board.

It is enforced by `.githooks/pre-push`, which runs that gate and refuses the push on a red. Install it once
per clone:

    git config core.hooksPath .githooks

Two ways in, and one of them works where hooks do not. Push through the script:

    bash host/tests/push.sh

It runs the gate set (the Makefile's `GATES` less `protected`, `device-build` and the two `negative-controls`
halves), then `device-build`, refuses on either being red, refuses a dirty tree - what is pushed must be the tree
that was built - and only then pushes.

**What that set costs, measured (2027-01-02).** It is not a fast loop. On the box that builds the frames it read 153
gates, swept 635 frames and ran 101 suites in about fifteen minutes; the paragraph here used to call it "about four
seconds", which was true when the `GATES` block held a handful of checkers and has been false since the sweep and the
suites joined it. A door whose size claim is two hundred times out is a door a reader learns to walk around, which is
what happened on 2027-01-02: the set was read with the proofs, the door was not, and the door's red was blamed on the
tree.

**What the door reads as red.** The set it runs is `host/tools/gates/run.py`, so a gate that cannot run reads UNRUN and
is named in the summary, exactly as in the set a person runs by hand - a missing tool is not a failure of the tree, and
a door that says otherwise teaches the next person to bypass it. The one token that makes a gate UNRUN is the runner's
own `NOT RUN`, which is why `host/render/cbmc_proofs.sh` prints it: its line said "did not run" until 2027-01-02, so a
box without cbmc read `cbmc FAILED` through the door and `cbmc UNRUN` through the set. In CI the same absence is
FAILED, by the runner's rule and by design - the workflow installs cbmc, so its absence there is a broken job.

**The range, before the push.** `push.sh` reads the remote's main and runs `check_verdicts.py --push-check` over the
commits it is about to send. More than one device-changing commit in one push is refused, naming them: a push creates
one run, for its head, and the rest would be judged by nothing until the dispatcher repairs them at the cost of a red
run on main. An `ls-remote` that comes back empty refuses too. This environment sets `core.hooksPath` to `/dev/null`,
so the hook below is inert here while looking installed; the script is the path that cannot be disabled by forgetting
to install anything. Use both: the hook for a clone that honours it, the script everywhere.

A push made with `--no-verify` is a push with no result, not a push that passed: the hook is the only thing
between a host-green tree and the chip, and skipping it means the tree went to the branch uncompiled. When
the hook refuses, fix the tree and push again; there is no state in which pushing past it is the right move.

Two things this does not do. It does not run on the host's compiler, so a host-only defect still needs the
fast set. And it does not run the device binary: a build proves the tree compiles for the target, not that
the target behaves, and there is no board here to prove the second.

## The driven record: how to ask a page a question (2026-12-10)

A frame says what a page looks like. It does not say what a turn, a press or a key does, and the question
"can a person reach this" is answered by driving the page and reading what happened. This is the interface
to that driver, because a token set that lives in a message drifts: two people write sequences against it
and one of them is wrong.

**Run one.** `HB_DRIVE=<n>` presses n times; `HB_DRIVE_SEQ=<steps>` sends an explicit sequence, and its
step count becomes the press count. `HB_DRIVE_TICKS=<n>` overrides how many handler passes the drive gets
(the default is `n*12+40`, which is more than a tap needs and enough for a hold).

**The steps are named.** A sequence is comma separated, and each name is translated into the input the
board actually has:

| name | rotary board (encoder) | keypad board |
| --- | --- | --- |
| `next` | one detent forward | the NEXT key |
| `prev` | one detent back | the PREV key |
| `enter` | a press | a press |
| `back` | the back key | the back key |
| any single character | itself | itself |

`HB_DRIVE_KEY=<name>` takes the same names for the single-key form (`HB_DRIVE=3 HB_DRIVE_KEY=prev`).
A run of characters with no comma is a run of steps, so `HB_DRIVE_SEQ='>>>'` still means three detents.
A name the probe cannot translate is recorded as `name(?)` and is not sent, so a typo is visible in the
record instead of reaching the page as a space.

**The two paths are not the same path, and this is the part that costs a day if it is assumed.** On a
keypad board LVGL consumes NEXT and PREV for focus movement before any object sees them
(`indev/lv_indev.c:766-779`: LV_KEY_NEXT goes to `lv_group_focus_next`, never to `lv_group_send_data`). A
detent in navigate mode does the same (`lv_indev.c:1073-1090`). So a page object that owns a key handler
"on NEXT" cannot be reached by any board's real input. What a page can act on is the turn the reader
offers it: `hb_input_indev.c`'s `HB_RK_NEXT` path tries the focused object's scroll, then
`hb_app_page_turn(+1)` when the ring is at the body's edge, then focus movement. A page that turns
implements `hb_app_page_turn`, and the drive line counts those turns in `turned=`.

**The record.** One line per run, appended to `/tmp/hb-render/drive.txt`; the group order line goes to
`/tmp/hb-render/group.txt` in its own file on purpose. The fields a check reads:

- `scene`, `board`, `input` (keypad, encoder or none), `delivered=<got>/<want>` (a short count is a silence,
  not a page with nothing left), `key` (the first step's kind), `keys` (the steps asked for, in order),
  `n` (the press count).
- `before`, `after` (the body's scroll offset), `fy0`, `fy` (the focused object's y), `bodyh`.
- `what` (scrolled, page, focus, nothing, silence), `scrolled`, `page`, `focus`, `focus_visible`, `ring`
  (body, back, other or none).
- `seq` (per press: `+N` a body move, `f` a focus step, and the count of presses that did nothing),
  `moved`, `stepped`, `turned`, `idle`.
- `clicks_sent`, `clicks_dropped` (Q702's instrument: a press that reached the button's callback, and one
  the deferred path refused because the object was gone).
- `keyev` (how many LV_EVENT_KEY events a widget actually took), `keyto` (the group index of the object that
  took one, `-1` for none), `tgt` and `teardown` (the constructed press Q703 needs).

**`focus=` and `keyev=`/`keyto=` answer different questions, and reading one as the other has cost two
wrong conclusions in one night.** `focus=` and `ring=` say where the ring is now - they are the probe's
belief, read off the group after the drive. `keyev=` and `keyto=` come from the event itself: a watcher on
the focused object counts the KEY events delivered to it and records the group index of the object that
took one. A line that says `focus=no ring=other keyev=0` therefore has two readings - the press went
somewhere and moved nothing, or the press never reached a widget at all - and only `keyev=0` with a
`what=nothing` distinguishes them, which is why the pair exists. On a rotary board `keyev` is always 0:
LVGL's encoder path sends PRESSED and CLICKED but never LV_EVENT_KEY (`indev/lv_indev.c`, the LV_KEY_ENTER
branch), so a KEY-event count cannot be evidence about an encoder press at all. There the instrument is
`clicks_sent` and `stepped=`, and a fix that listens for LV_EVENT_KEY cannot reach that board however
right it is on a keypad one - which is Q705, and it sat under every frame we drew for a whole evening.

**Two worked examples.**

    HB_DRIVE_SEQ='next,enter,prev' HB_BOARD=cardputer ./render app subghz
    -> keys=next,enter,prev delivered=3/3 input=keypad key=next

    HB_DRIVE_SEQ='next,enter,next' HB_BOARD=t-embed-cc1101 ./render app subghz
    -> keys=next,enter,next delivered=3/3 input=encoder key=detent

A page that turns both ways reads `turned=2` on the second line. `HB_ALLOW_DIRTY=1` is for a hand run on a
tree with uncommitted changes: the binary refuses to write a record it cannot name a commit for, which is
the same rule as everywhere else here.

## pages: the deploy step can lose an artifact that is there (2026-12-10)

The pages workflow failed twice on main with the same annotation, at 5715cae1 and at 66d25706:

    Error: No artifacts named "github-pages" were found for this workflow run.
    Ensure artifacts are uploaded with actions/upload-artifact@v4 or later.

The artifact was there both times. In the run's own artifact list it is `github-pages`, 4,365,453 bytes
at 66d25706 and 4,365,430 at 5715cae1, not expired, and the step that made it
(`actions/upload-pages-artifact@v3`) completed success at step 5 of 6; the deploy step (`actions/deploy-pages@v4`)
failed at step 6. The same workflow with the same repository settings succeeded at 18:02 (b8455323), 18:18
(7f5a3b82) and 18:36 (d93523b3), which is what makes it GitHub's handoff rather than a permission, a Pages
setting or the tree.

What to do: re-run the failed job. That is what the three successes were, and a retry around the deploy step
would make the workflow self-healing. **Do not file this shape as a register row** - a red that is really
GitHub's handoff teaches the register to lie, and it costs a run to prove again.

What to watch for instead: the version where the artifact really is missing. Then either the upload step is
red, or the artifact list is empty, or the name is not `github-pages`. Those are the tree's and they are
worth a row.

## Quarantined gates

Four gates can be parked. They are counted in the set, a parked gate that fails does not fail the run, and the gates
badge on the README cannot say so on its own - the sentence under the badges says it, and this section says what each one
is waiting for. A
quarantine is a debt with a date, not a home: each returns to blocking when the condition in its row is met, and nothing
here may be extended by editing this table without recording the decision that extends it.

Parked 2026-12-11 (the commits that added the entries: ee025e84 for `editing`, c143ce58 for the two controls halves).

| gate | row | why it is parked | it returns when |
| --- | --- | --- | --- |
| `editing` | Q726 | its own line says its subject cannot move ("with the reset off terminal reads '0'"), so it can neither pass nor fail for the reason it was written | it reads a value that can move, proved by going red on a planted editing defect |
| `negative-controls-a` | Q747 | 21 of 65 registered controls have no control at all, which is exactly the cap, so the cap has stopped limiting and started hiding | every registered item is controlled or reasoned |
| `negative-controls-b` | Q747 | the same debt, same condition, on the other half of the plants | the same |
| `citations` | Q742 | closed rows are still cited as live in 165 sites across 61 files, which is a pass over the register and not a firmware defect | the citations pass is run |

What still holds while they are parked: the naked count prints on every run whether or not it blocks, and the gates
badge counts these four in its set. `host/tests/check_readme_quarantine.py` (gate `readme-quarantine`) holds this table,
the README sentence and the runner's `QUARANTINE` / `QUARANTINE_SINCE` together, so a gate cannot be parked in one place
and stay invisible in another.

## The harness's precondition, and what a local frame count is worth

A plain `make -C host/render sweep` on this box fails 11 of 30 frames and 2 of 32 scenes, and the sentence is
"refused: this device could not check the image it booted - no manifest on this device". It fails the same way at
6d98ce6c, the commit the gates workflow called green, and it fails the same way with the harness's card directory moved
aside. So it is not the tree and it is not that directory's existence: the harness's boot-trust precondition cannot be
met on this box, and every scene that needs a gated effect logs a refusal.

What that means for evidence, written here rather than carried:

- **A local sweep count is not evidence.** Any frame number quoted from a local sweep is unproven until the precondition
  is seeded, because the scenes that need it cannot draw and the ones that do are drawn under a device state no board
  produces.
- **The CI gate set is the standing evidence for anything frame-derived.** Those are gates that can fail and did: the
  set line at 6d98ce6c reads 118 of 120 read, 115 green, 0 failed, 3 quarantined.
- **The mechanism is the same one the app layer had** (Q828's neighbour, the applayer precondition): a harness that needs
  a precondition and does not state it produces a red that everyone learns to read past. The fix is to seed the card the
  way `host/tools/manifest_fixture.py` seeds the applayer case - a real image, a real manifest, the real evaluation - or
  to drive the scenes that need gating from the build that can verify. Not written yet; the row is open.

## A red that appears after a change: run the base with the same command

A red that shows up after a change is not evidence about the change until the commit before it has been run the same
way. Two runs on your own binary cannot tell you what the base did, and two green runs on a build that already carries
the defect prove nothing about it - the comparison has to be against another tree.

Measured on 2026-12-13: `make -s sweep` reported `350 frames, 0 failed` at ae8c1fba and `350 frames, 129 failed` at
8642eb5f, a commit that changed one file. The two runs before that A/B were both on 8642eb5f's own binary and both read
green, and the "the rects are identical" check compared that binary with itself. `git checkout <base>` in the same tree,
run the same command, and say in the report that the base was run and what it printed.
