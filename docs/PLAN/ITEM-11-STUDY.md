# Item 11 study - the effects the gate only pretends to decide

Read at `a4894aa`, before any plan. The row was written at `7aa811e`; one of its four findings has since
been closed, so this study re-inventories rather than trusting the row, and says what the row is
actually about now.

## What the row says

At `7aa811e` the gate decided four effects (`SCOPED_APP`, `GPIO_DRIVE`, `CONSOLE_WRITE`, `LOCK_SET`);
`RADIO_TX` had no call site, `CARD_WRITE` was recorded with `HB_OK` on the web path instead of gated,
`ERASE` had none, and `IR_TX` was gated behind a function nothing called. The row's why: a token is
only worth minting for an effect the gate actually stops, so the station and the token work would land
on a gate that decides half of what its own header claims.

## The inventory at `a4894aa`

Every call site, by effect, from `grep HB_EFFECT_` over `components/qareen/src`:

| effect | where it is decided | state |
| --- | --- | --- |
| `SCOPED_APP` | `hb_app.c:87` | gated |
| `GPIO_DRIVE` | `app_gpio.c:117` via `hb_effect_run_gated` | gated |
| `CONSOLE_WRITE` | `hb_console.c:193`, `screen_settings.c:76` via `hb_effect_run_gated` | gated |
| `LOCK_SET` | `hb_console.c:480,487` via `console_write_effect` | gated |
| `CARD_WRITE` | `hb_web.c:231` `hb_gate_check(HB_EFFECT_CARD_WRITE, HB_AUTH_MANAGEMENT_TOKEN)`, outcome recorded at `hb_web.c:340` | **gated - the row's finding is closed** |
| `RADIO_TX` | nothing | no call site |
| `IR_TX` | nothing | no call site |
| `ERASE` | nothing | no call site |
| `DEAUTH`, `JAM`, `CRED_CAPTURE` | nothing | refused by design |
| `BASELINE_SET` | `hb_baseline.c` | recorded only, by design |

`CARD_WRITE` moved because Q353 closed landed after the row was written: the HTTP path now asks the gate and
`deny`s with the gate's own decision name, and the outcome record carries `authority: management_token`
instead of the `ungated: management token` proof string the row quotes. So the row's second gap is
gone, and the row's premise - "half of what its own header claims" - needs re-deriving from the tree.

## What the four remaining gaps actually are

The row groups `RADIO_TX`, `CARD_WRITE`, `IR_TX` and `ERASE` as "the four that matter most for what
this device can do to a radio, a card or a lock". With `CARD_WRITE` closed, the three left are not
ungated capabilities. They are capabilities the product does not have:

- `RADIO_TX` maps to claim `C13`, and `hb_claims.h:179` declares `C13 SUB-GHZ TRANSMIT` as
  `HB_DEC_REFUSED`. The register says the product refuses to transmit; nothing in the tree transmits.
- `IR_TX` maps to `C15`, and `hb_claims.h:185` declares `C15 IR TRANSMIT` as `HB_DEC_STUB` - declared, not
  refused, and not implemented. `hb_hal_ir.c` holds the gate the row names and nothing calls the function
  that would reach it, so the register's word for it ("stub") is the accurate one and the tree agrees with
  the register here.
- `ERASE` has no implementation and names no claim at all: `hb_gate_effect_claim()` (`hb_gate.h:205`) has
  no case for it, so it returns NULL, and no row in `hb_claims.h` describes it.

So the row is not "gate three ungated capabilities". It is: **an effect enum and a gate header that
claim to decide twelve effects, of which three are effects the product has decided never to perform.**
That is a different defect with a different fix, and the fix is cheaper: the enum and the register
should say which effects are refused-by-decision, so that a future call site cannot reach a radio, a
card or an erase without meeting the gate - and so a reader of the gate's header is not told the
device does something it refuses to do.

## Questions a plan has to settle

1. **Does an effect with no implementation belong in the enum at all?** Two readings. (a) Keep it: it
   is the place a future call site must pass through, and the `_Static_assert` rows
   (`HB_EFFECT_AUTH_ROWS`, `HB_EFFECT_TARGET_ROWS`) are what force a new effect to declare its
   authority and its target. (b) Remove it: an enum member nothing can reach is a claim, and the
   register already carries the claim as refused. The tree's own habit (a field nothing reads is a
   finding, item 37) points at (b); the token work points at (a).
2. **What does "refused by decision" have to look like in code?** If `RADIO_TX` stays, the gate must
   refuse it for every authority - not fall through to a class that allows it - and a checker should
   prove the refusal, not a comment.
3. **`ERASE`.** No claim row, no implementation, no call site. Either it is an effect with a register
   row or it is dead weight in the enum. This is the one of the three with no answer anywhere in the
   tree today, so the plan must decide it first.
4. **Does anything the product does today act on the world without a gate?** That is the question the
   row exists for, and it is not answered by the enum: it is answered by walking every write path
   (radio, card, GPIO, console, lock, baseline) and asking which of them reaches the gate. The
   inventory above says five do; the study has not yet proved that no sixth path exists.

## Next step

Question 4 first, because it can only shrink the rest: a write path that reaches the world without the
gate is a defect the row must fix, and a path that does not exist cannot be ungated. Then 3, then 1
and 2 together, then the plan.
