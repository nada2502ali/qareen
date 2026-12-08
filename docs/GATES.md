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
| host tests | `make -C host/render vendor && make -C host/render tests` | 0 | `tests: 17 of 17 suites ran, 0 failed, 0 skipped` |
| application layer | `make -C host/render applayer` | 0 | `applayer: 5 cases, 22 checks, 0 failed` |
| render sweep | `make -C host/render sweep` | 0 | `sweep: N frames, 0 failed (render built <time>, newest source <path>)` - and, when a manifest declares no panel size, `(skipped: <board> - no panel size in the manifest)` - the count must match the frames the run rendered, and the two times must bracket the sources under review |
| caller gate | `make -C host/render callers` | 0 | `check_callers: N non-static definitions, N on the baseline, none new` - the counts move with every file that lands, so the row asserts the invariant (`none new`), not the number |
| buffer warning gate | `make -C host/render warn` | 0 | `warn: N sources fit their buffers` - N moves with the source count, so the row asserts that every source fits, not how many there are |
| repo graph | `make -C host/render graph` | 0 | `graph: two runs identical, <sha> graph.json, artifacts copied` |
| error codes | `make -C host/render codes` | 0 | `check_codes: N HB_ERR_* values, all distinct; hb_result_name names every code, and the console has an arm for every chain code` |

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
components/, host/, tools/ and sim/ from that archive; runs the pipeline twice in differently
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

Written after Q185, Q219 and Q222, each of which added a field or a comparison that looked finished.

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

## A frame is bound to a board, and the dump is a snapshot (Q235, Q236, Q237)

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

**What that costs, stated rather than implied.** CBMC and the fuzzers are the two gates only the
runner can do here, because they need packages this development box does not have. With `gates.yml`
on dispatch they no longer run on every commit: they run when someone asks for them. A green local run
says nothing about either, and no report may imply it does. When a change touches the gate, the token
verifier, the fill, the record writer or any parser that has a CBMC harness, dispatch `gates.yml` and
quote its line.

The rule that survives unchanged: local gates before every push, and the report carries their last
lines and exit codes.
