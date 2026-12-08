# Item: Q477, the event bus nobody listens to, and the figure that cannot fail

## The defect

`hb_event_subscribe()` has no call site anywhere in the product. Eight publishes go into the queue
across four types, the dispatch task finds no subscriber and drops them, and two numbers are then
drawn as a health figure:

| type | published from |
| --- | --- |
| HB_EV_PERM_DENIED | `hb_app.c:81` |
| HB_EV_APP_CRASHED | `hb_app.c:245`, `hb_app.c:257` |
| HB_EV_PERM_CHANGED | `hb_perm.c:23` |
| HB_EV_SCOPE_CHANGED | `hb_scope.c:48`, `hb_scope.c:75`, `hb_scope.c:120`, `hb_scope.c:144` |

`screen_settings.c:280` draws "N of M" from `hb_event_dropped()` and `hb_event_published()`. M
counts publishes, N counts losses to a full queue, and with no subscriber every event is dropped on
delivery rather than on overflow - so the line reports a zero it cannot ever fail to report. A figure
that cannot fail is not a measurement; it is furniture with a number in it.

## What the fix is, in two parts

1. **A type with no consumer is not published.** Either a type has a subscriber and something acts
   on it, or the publish comes out and the event type goes with it. That is a decision per type, and
   it is the design question in this item: what actually needs to hear that the scope changed, that a
   permission changed, that an app crashed, that a permission was denied. The likely answer is that
   the screens that show those states rebuild on the event instead of on a poll, and that is worth
   doing because it is what makes "the panel never changes under the person silently" (the phase's
   rule 4) implementable rather than hoped for.
2. **The figure goes or it becomes one that can fail.** "Events dropped" stays only if a drop is
   possible with a subscriber present: the queue can overflow when a slow consumer falls behind, and
   that is a real loss worth counting. What may not stay is a count of losses that is structurally
   always zero because nothing was ever delivered.

## How it is proved

* `host/tests/check_event_wiring.py` is red at `c9a7353` (8 publish sites over 4 types, 0 subscribed
  types, 4 unwired, 4 failing) and green when every published type has a subscriber. It is wired as a
  gate in the commit that makes it green, not before.
* A suite that proves the other direction: with a subscriber present, a full queue drops an event and
  `hb_event_dropped()` moves; without a subscriber, nothing is published at all. Both numbers are
  asserted, so the figure on the panel is a measurement rather than a constant.
* `check_citations` must resolve Q477 once the row lands in a drop; the checker cites the number
  before the row exists, which is why it is one of the three unresolved citations at `c9a7353`.

## What this item does not claim

It does not add a second event path. One queue, one dispatch task, subscribers registered where the
state they show lives; if a subscriber needs to run off the dispatch task, that is its own item.
