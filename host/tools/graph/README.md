# host/tools/graph

Two things live here: the feature-map pipeline (Joern builds the CPG, graphify merges a feature layer on
top) and the caller-list tools the verifier uses. Both are scripts, not notes; neither carries a path from
the machine it was written on.

Versions proven together on 2026-12-07, on the Qareen tree at 116db38:

| tool | version | how it was installed |
| --- | --- | --- |
| joern | 4.0.703 (`joern-cli-linux-x86_64.zip`, 1,843,545,591 bytes) | unzip into a prefix, no root, no build |
| JDK | Temurin 17.0.21.1+2 | Adoptium tarball into a prefix, no root |
| graphify | 0.9.110 (PyPI `graphifyy`, two y) | `python3 -m venv <venv> && <venv>/bin/pip install graphifyy` |

Joern 4.0.703 is compiled for class file 61 and a JDK 11 refuses it, so the JDK is not optional. Pin
graphify to 0.9.110: it is what pip resolves on Python 3.10, and a newer release can change the graph.

The install needs network, once. Nothing else here does. A build step must assume a provisioned toolchain,
check for it, and fail loudly; it must not download 2 GB on a commit.

## Environment

    export JAVA_HOME=/path/to/jdk17
    export JOERN=/path/to/joern/joern-cli     # the dir holding joern-parse and joern
    export GV=/path/to/venv/bin/graphify      # optional for callers.sh, required for the map

`env.sh` checks all of them and prints the missing one. Nothing defaults to a sandbox path.

## Files

| file | what it does |
| --- | --- |
| `env.sh` | shared dependency check, sourced by the others |
| `cpg.sh <tree> <out.cpg>` | build the Joern CPG for a C tree |
| `callers.sh <tree> <function> [cpg]` | definitions, callers, call sites from Joern, then graphify on the same tree, then the files where the two disagree |
| `verify-tip.sh <tarball> <function> [workdir]` | unpack a clean tree, build the CPG, run `callers.sh` on it |
| `build_feature_map.sh <tarball-or-tree> [workdir]` | the whole map: CPG, three dumps, graphify, feature layer, merge, FEATURES.md |
| `feature_map.py`, `build_layer.py`, `feature_md.py` | the three stages the wrapper calls |
| `sc/{dump,edges,res}.sc` | the Joern dumps the feature map reads |

## Two rules that cost a debugging session each

1. **Never call `graphify extract`.** That subcommand runs an LLM backend. `graphify update` is the no-LLM
   path and the only reproducible one; the help text advertises `extract` for CI, which is wrong for us.
2. **The tree must sit at a fixed leaf path** (`<workdir>/graph/qareen`). `graphify merge-graphs` prefixes
   every node id with `<parent-dir>_<tree-dir>::`, so the same tree in two differently named directories
   produced two different `merged.json` files. `build_feature_map.sh` pins the layout and `build_layer.py`
   normalises the prefix to `qareen::`; with both, two runs in differently named workdirs are byte-identical.

## Two c2cpg defects, written down because they are silent

1. **A path component named exactly `tests` is dropped.** No error, no warning, no entry in the scan report.
   Proved with a four-directory probe: `host/tests`, `host/tst`, `host/testsuite`, `host/unit`, each holding
   one trivial `.c`; the scan contained three files and the one under `host/tests` was not among them. It is a
   rule about the directory name, not about the code. On Qareen this hid all 29 files of `host/tests`,
   including every test caller.
   `build_feature_map.sh` renames `host/tests` to `host/testsuite` in its private copy and maps both the path
   form and the slug form (`host_testsuite_`) back afterwards, in the dumps and in graphify's own graph.
   Use a temp name that cannot collide if you change this; `host/testsuite` collided with 8 existing ids.
2. **A file whose `#include` does not resolve is dropped**, also silently, and it does not appear in the scan
   report either. Passing the include paths (`host/port/include`, the cbmc stub dir, `components/qareen/include`)
   recovered 7 of the 37 files that were missing on Qareen at 116db38.

`cpg.sh` prints `parsed .c N of M` and warns when N < M. That line is the point: a parser that reports zero
errors while reading two thirds of a tree is the failure mode this whole directory exists to avoid.

## What the two tools are each blind to

Measured on 116db38, and the reason `callers.sh` prints disagreements instead of trusting one side:

- Joern parses 119 of 119 only after the rename and the include paths above; without them it read 82, and with
  the includes alone 89. Either way the missing files are invisible in the report.
- graphify parses all of them but loses call edges inside files it does parse. On
  `hb_hal_radio_acquire` it missed `app_ble.c`, `app_nfc.c` and `app_wifi.c`, which Joern has.

Neither is authoritative alone. A coverage assertion (parsed `.c` count vs tracked `.c` count) belongs in
whatever runs this on every push, or the map loses a third of the tree without saying so.

## The graph is a build output

`graphify-out/` is not committed and is listed in `.gitignore`. A committed graph is what let every clone inherit a stale one, and the wrapper would then compare a cold run against an inherited graph and either refuse forever or pass on whatever was last committed. Regenerate it; do not store it.
