# Pull requests ready to open

Two branches are finished and worth merging. Each entry names the branch, the title to give the pull request, the
description (what changed, then how it was proved), and the create link. A branch that is still moving is not listed
here; it appears when the work lands.

---

## ui/sheet-launcher

Create: https://github.com/nada2502ali/qareen/pull/new/ui/sheet-launcher

Title: the sheet launcher: pages that own their actions, a comparator that scores them, four screens at zero

What changes:

- The sheet's launcher pages replace the old screen set. A page owns its actions and its back at the footer, so a
  screen's back control is declared where it is drawn rather than by a global rule.
- The comparator scores counts field to field instead of by picture similarity, and refuses to score counts when a
  tree has no `fields` block, so a tree that cannot be scored is never reported as scored.
- The band comparator and its naming rule, so a band's name is checked against the drawing rather than typed twice.
- Screens 8 (Sub-GHz band), 10 (NFC), 22 (Console) and 24 (Lock) rebuilt to the design.
- The page teardown check and the declared-card order check.

How it is proved:

- Each screen is measured at zero difference against its design picture by `host/tools/sheet/compare.py`, on the
  t-embed board. The board and the gate that said so are named in each screen's record.
- The gate that reads frames writes the frames it reads, so the evidence is in the tree rather than in a run.
- Screen 8 is at zero without the CC1101 driver: the page says MODULE DETECTED / NO RECEIVE PATH IN THIS BUILD,
  which is the honest sentence available without the driver, so the screen was not held waiting for it.
- Harness stubs panel flush and board I/O; compile-verified and frame-verified only; nothing has run on hardware.

---

## repo/branch-rule

Create: https://github.com/nada2502ali/qareen/pull/new/repo/branch-rule

Title: the branch rule: one fix or one screen, deleted when merged, pushed at every report point

What changes:

- `docs/DECISIONS.md` records the branch rule: a branch exists for one fix or one screen and its name says which
  (`fix/<row>`, `screen/<n>`, `harness/<what>`); it is deleted when it is merged; unmerged work lives no longer than
  a week without a register row saying what it waits for; work is pushed at every point where it would be reported.
- `docs/PRS.md`, this file, so a finished branch has a description ready to paste rather than one written from
  memory later.
- Q741, the row that accounts for `khawf/attack-foundation` under the week rule.

How it is proved:

- Documentation and one register row. Nothing here builds; the row is checked by `host/tests/check_register.py`,
  which runs as a gate line.
