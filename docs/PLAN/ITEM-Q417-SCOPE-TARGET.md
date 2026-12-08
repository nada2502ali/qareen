# ITEM Q417: the scope restricts nothing

## The fact
`hb_token_covers()` checks the CIDR only when the target is non-zero, and every gated call site passes
zero: screen_settings, hb_baseline, hb_console, app_gpio, hb_hal_ir. So the product's central
restriction restricts nothing, while the token's CIDR field, the scope screen and the record's target
all read as enforcement.

## The shape (owner, this run)
1. **Network-bearing effects with a zero target refuse.** One refusal path, one sentence the operator
   reads, one frame that shows it. That is the fix, and it is not a taxonomy.
2. **The non-network sites are stated, not made to look checked.** Screen, baseline, console, GPIO and
   IR are not network effects, so a CIDR can never be what governs them; today they pass a zero through
   a check that was never going to apply. The gate says, in one place, that this scope does not govern
   that effect and that the scope claims network reach only. That is a row, not a build.
3. No capability taxonomy while the freeze is on.

## Boundary
If honest refusal plus that statement needs more than an assert and one refusal path, the shape comes
back to the owner before it is built.

## Harness cap (owner, this run)
The console harness stops at info, help and the recovery variant asserted. `hb_crypto_strerror` is a
sentence a human reads, so it is not stubbed with a fixed value: if it is a pure code-to-string table,
it moves to its own unit and the real one links. If it drags the module in, it is stubbed only with an
allowed line saying the console can print a crypto error and this harness will not show the real
sentence. If the closure wants a fourth and fifth round of stubs, the console-testability row goes back
on the queue as its own row.
