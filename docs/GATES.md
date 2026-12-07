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

| gate | command | exit | last line the gate prints on a pass |
| --- | --- | --- | --- |
| device build | `. ~/esp-idf/export.sh && idf.py -B build build` | 0 | `Project build complete.` and no line containing `error:` |
| host tests | `make -C host/render tests` | 0 | `tests: 15 of 15 suites ran, 0 failed, 0 skipped` |
| application layer | `make -C host/render applayer` | 0 | `applayer: 5 cases, 22 checks, 0 failed` |
| render sweep | `make -C host/render sweep` | 0 | `sweep: 222 frames, 0 failed` |
| caller gate | `make -C host/render callers` | 0 | `check_callers: 326 non-static definitions, 90 on the baseline, none new` |
| buffer warning gate | `make -C host/render warn` | 0 | `warn: 56 sources fit their buffers` |
| error codes | `make -C host/render codes` | 0 | `check_codes: 29 HB_ERR_* values, all distinct; hb_result_name names every code` |

The counts move when the tree grows; the shape does not. A run that prints `tests: 11 of 15
suites ran, 4 failed` and exits 2 is a failure even though it contains a plausible number, and
that is exactly the line this gate used to print without the second half.

A cold device build from a fresh unpack takes longer than a single command window allows; it
is run in two calls, and the second call finishes it. A warm build is about twenty seconds.
