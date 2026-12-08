# ITEM FRAME-FRESHNESS: a frame must prove its pixels, not only its commit

## What happened
The no-card sentence was fixed at 1990b3c and the suites were rebuilt, but the render binary was not.
The frame was rendered from a binary built one edit earlier, so it showed the old wording while the
layout record named the new commit. I caught it by reading the layout text. That is a person catching
it, not a check.

`check_frames.py` verified the commit in the record. It could not tell that the pixels were older than
the record, because the record said what it was told.

## The two holes
1. **Stale binary.** Built before the last source edit. Record names the new commit; picture is the old one.
2. **Dirty tree.** Binary newer than every source, but built from a tree that is not the commit. Same result:
   a picture the commit does not contain, under a commit hash that says it does.

## The rule
`host/render/main_render.c` refuses to render, exit 3, writing no frames, when:
- any `.c` it compiles under `components/qareen` or `host/render` is newer than the binary itself, or
- `git status --porcelain` shows any modified `.c`/`.h` (override `HB_ALLOW_DIRTY=1` renders from a working
  tree and records `dirty:true`, for a fixture that is deliberately not a commit).

The record now carries `built_at` (binary mtime), `newest_src` (newest compiled source) and `dirty`.
`check_frames.py` fails a frame whose record has no build times, and fails one whose `built_at` is older
than its `newest_src`. A stale frame is now a red check instead of something someone has to notice.

## Proof both ways
- Red, stale: `touch` a compiled source, run render -> `render: this binary is older than a source it
  compiles (built 1796735557, source 1796735561)`, exit 3, zero frames written.
- Red, dirty: edit a source without committing -> `render: the tree has uncommitted source changes`,
  exit 3, zero frames written.
- Red, stale record: a green layout with `newest_src` set past `built_at` -> check_frames reports
  "binary built before a source it compiles".
- Green: rebuild from a clean tree, render, check_frames passes every frame.

## What this does not prove
It does not prove the binary was built from the commit named in `HB_COMMIT` - it proves the binary is
newer than its sources and the tree is clean, which is the same thing when the commit was made before
the build. The order (commit, then build, then render) is what the gate holds you to.
