# Item 12b review - what the plan got wrong before it was written

Three flaws, found by reading the plan against the tree, all fixed before the code was written.

1. **An exclusion file, first draft.** The plan first gave a third state, "listed in `device-excluded.txt` with a
   reason", copying `host-excluded.txt`. Flaw: nothing needs it today, and an empty exclusion file is an invitation.
   Dropped. The two states are the two things that actually happen, and a file that genuinely belongs in neither image
   will need its own decision with its own row rather than a line someone adds at midnight.

2. **Counting the included file as an orphan.** `boards/hb_manifest_gen.c` is generated and pulled in by
   `#include "hb_manifest_gen.c"` at `hb_board_profile.c:14`. A check that only looked at the CMakeLists block would
   have failed on the tree on its first run and been "fixed" by adding the file to `SRCS`, which defines every board
   twice and breaks the link. The rule reads the includes, and the message says "compiled inside" so the next person
   does not repeat that mistake.

3. **A check that cannot fail.** The first shape only compared `disk - dev` and reported it. With the tree as it is
   that set is empty, so the check would have printed a pass line on a tree where the leg was broken and nobody would
   have known. The red proof is a planted file under `src/core/`, and the empty case is a failure, not a pass.
