# Item 8, study: the 135 px panel and the sixteen pages that lose a row

Measured at `c0a5f29`, by rendering the cardputer frame set exactly as `sweep.sh` does
(`./render scenes`, `./render apps`, then `recovery` and `lock`), 46 frames, and reading
each frame's `short` field. Nothing here is inferred from the queue's text; where the
queue's text disagrees with the tree, the tree is quoted and the disagreement named.

## What the tree measures

- `check_short: cardputer: 46 frames, 16 short of three rows (worst 22 px)`.
- The other four boards: `0 short of three rows` of 46 each.
- All sixteen short frames are short by the same 22 px. It is one shape, not sixteen.
- The cardputer record's budget: `status 32, header 0, actions 0, activity 14, content 89`.
  135 = 32 + 14 + 89. The body asks for 111 px and is given 89.

The sixteen, each `short=22`:

    03-defense-center   06-terminal   06-terminal-typed   10-csi-motion
    app-ble    app-csi    app-defense    app-files    app-ir    app-logs
    app-monitor    app-nfc    app-sensors    app-settings    app-subghz    app-terminal

## Two numbers in the row are stale, and that matters to the answer

The row says "fifteen cardputer frames" and "a 25 px band, an 18 px header and a 14 px
footer leave 89 px of content". At `c0a5f29` it is sixteen frames, the band is 32 px and
the header is 0 px. The 89 px of content is still 89 px, because the two changes cancelled:
the band grew by 7 and the header went from 18 to 0. So the row's arithmetic lands on the
right number from the wrong terms, which is the kind of sentence that keeps being quoted
after the terms rot. Any answer here should be written against the record's fields
(`budget.content`) and not against a sum done by hand.

## The three answers, with what each costs

**(a) The page declares fewer rows at 135 px.** The page says "two rows" on this panel and
the record carries that number, so the shortfall becomes zero by construction and the note
stops being owed. Cost: a per-panel constant inside every page, and a second grammar for
the same page. The risk is that "declares fewer rows" becomes the way any page silences
its own shortfall: a page that loses a row to a bug and a page that plans for two rows look
identical in the record unless the declared count is itself checked against the panel's
measured capacity. If this is chosen, the check has to be that the declared count equals
what the panel's content height divides into, not that the shortfall is zero.

**(b) The counters row moves.** The activity row (14 px) merges into the band or the
header, which buys 14 px of the 22. It does not buy all of it, so this answer either needs
(a) as well or it needs 8 px from somewhere else. Cost: it touches the chrome every page
shares, so every measurement taken against today's chrome is re-taken, and it lands in
front of item 10 (one Back, always visible), which changes the action bar and re-measures
the body anyway.

**(c) The 135 px panel gets its own grammar.** Item 22 is one concrete answer for the
launcher; this is the general rule behind it. Cost: the largest of the three, and the only
one that stops the next twenty pages from becoming twenty findings, which is the row's own
reason for sitting where it does.

## What this study does not settle

Which of the three is a design call about the smallest panel, and it is the owner's. What
the study can say is the shape of the choice: (a) is the cheapest and silences the sweep
without changing what a person sees; (b) is a chrome change that cannot pay for itself;
(c) is the only one that answers the row's own late cost, and it is the one that needs the
most measurement before it can be written down.

My reading, offered as a reading: (c) as the rule, with (a) as the interim only if the
sweep must be quiet before the grammar exists, and (a) written as "the declared count equals
what the panel's content height divides into" rather than as "the shortfall is zero".

## Next step

The decision, then a plan for whichever answer is chosen: the plan names the pages it
touches, the checks that change, and the red-first proof for each. Nothing in `src/` is
touched before that.
