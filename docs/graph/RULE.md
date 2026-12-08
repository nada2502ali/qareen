# When the graph is updated

The user's rule, in his words: update it when it is worth updating. He first said "first thing", then corrected
himself, and the correction is the rule - this is judgement, not a gate, and it is not run after every fix.

The test is whether a stale map would mislead someone reading it. Update it when enough has moved that the graph
would send a reader to the wrong place: new files or deleted ones, a signature that callers depend on, a shared
resource with a new owner, or a feature that moved between modules. Do not update it for a fix that changes the
body of one function and nothing else - the graph is a map of what calls what, and a comment change does not move
a road.

Two things that are not judgement and stay as they are: the graph is regenerated cold (graphify-out is deleted
first, so no run inherits the committed graph), and every commit is appended to docs/graph/pending.txt so the
drain can report a backlog growing past a handful.
