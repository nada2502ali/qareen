---
id: design-deauth-watch
type: design
aliases: [deauth-watch, A1]
---
# DEAUTH WATCH: design

The first of the defensive apps. The research puts it first for a reason worth keeping: it builds the layer every
other app reuses - promiscuous capture, an 802.11 management-frame parser, the evidence log and the three-state page -
and it is the clearest gap in the field, because the attack firmwares in this class transmit deauth floods and cannot
detect one. If this app cannot show its own state honestly, no later app will.

## What the tree already has, and what is new

| piece | today | this app |
| --- | --- | --- |
| promiscuous capture | `app_defense.c` `frame_cb()`, through `hb_hal_wifi_promiscuous()` | reuses it; the callback counts subtypes 12 and 10 and nothing else |
| the radio lease | `hb_hal_radio_acquire`/`reclaim`/`give_back`, effect `HB_EFFECT_RADIO_RX` | takes the lease for its own name, gives it back on stop, reclaims a lease left by a previous run |
| region caps | `hb_region.c` | hops only the channels the region allows, and says which |
| the permission gate | `hb_app.c` at launch | declares no scope and no arming: it transmits nothing and reads only the air |
| the findings engine | `hb_findings.c` ring and per-rule counts | used for the edge findings, not for the severity |
| evidence log | `hb_evidence_write()` through the chain, from `hb_finding_record_drain()` | one record per finding, with the rule name, the reading, the window, the channel and the coverage limit; a session-end record is not written yet and this line says so rather than implying it (Q877) |
| **the rolling window** | - | new: counts per second over a 20 s window, with the window's own start and length recorded |
| **the classification** | deauth counted, not classified | new: broadcast vs targeted, reason code, protected (802.11w) or not, transmitter address |
| **the split detector** | - | new: a held severity for display, an edge finding for the record |
| **the three-state page** | no app draws one | new: LISTENING / REFUSED / UNMEASURED, with the sentence for each |

## The states, and what makes each one false

| state | drawn when | the sentence | what makes it false |
| --- | --- | --- | --- |
| LISTENING | the lease is held, the radio is in promiscuous mode, and a frame has been seen or the window has run | "listening on channel 6, 2.4 GHz only" | the lease is lost, the radio leaves promiscuous mode, or the window runs dry |
| REFUSED | the lease could not be taken, or promiscuous mode was refused | names the holder and the effect it holds | the lease is taken |
| UNMEASURED | the lease is held but no frame has arrived in the window | "no frame in 20 s on channel 6 - not the same as quiet" | one frame arrives |

The third state is the one this project keeps getting wrong elsewhere: zero frames is never drawn as safe. The page
says how long it has been listening, on which channel, and that a burst shorter than the dwell is heard on only part of
a sweep - the same caveat `app_defense.c` carries, for the same reason.

## The measurement, and how each number can come out the other way

| number | from | the other way it could read |
| --- | --- | --- |
| frames in the window | the callback's counter, sampled once a second | a window with no frames reads UNMEASURED, not zero-rate |
| broadcast vs targeted | addr1 of the frame: all-ones is broadcast | a targeted flood names one client, and the page says which |
| reason code | the reason field of subtype 12 | a disassoc carries its own reason, and is counted as disassociation, not deauth |
| protected | the Protected Frame bit | a protected burst is flagged as an attempt clients ignore, not as a successful one |
| transmitter | addr2, kept as a count per address (bounded list) | more transmitters than the list holds is stated, not truncated silently |

Thresholds are named constants beside the window, with the reason for each written where it is defined, because a
threshold that only lives in a comparison is a number nobody can argue with.

## The detector split

Two things, deliberately separate:

- **Held severity** - the highest severity the current window supports. It is refreshed by every frame that counts, so
  a page that refreshes while the flood continues never reads quiet. It decays only when the window itself falls back.
- **A finding is an edge** - fired when the short-window rate crosses its threshold from below *and* the severity
  crosses WATCH upward. It re-arms when the window falls back below the threshold. A second flood is a second finding;
  a sustained flood is one finding, not a stream of them.

This split already exists and is not the app's to rebuild: `hb_detect.c` keeps `edge_armed` per rule, sets it false on
the crossing and re-arms it when the window falls back, so `hb_detect_feed_raw()` returns one deauth finding per
crossing and none while the flood continues. The app consumes that finding; what it adds is what the finding does not
carry - the destination address (broadcast or targeted), the Protected Frame bit, and the transmitter - and the window
the page draws. Read out of `hb_detect.c` on 2026-12-24 rather than assumed; if the engine's rule changes, the app's
page follows it rather than a second copy of it.

The edge carries what the record needs: the window it measured, the counts, the dominant reason code, broadcast or
targeted, protected or not, and the transmitters, bounded and counted.

## The page

Rows, top to bottom: the health line (state and channel), the window's counts, the classification, the newest finding
with its time, the evidence line (how many records this session, and whether the last write landed), and the coverage
line. The coverage line is the permanent sentence for this board and does not move between states: **2.4 GHz only; no
5 GHz radio in this device.** Nothing on the page may name a 5 GHz channel, and the ui-copy gate is the one that will
hold that.

## Evidence

One record per finding and one at session end, through `hb_evidence_write()` with the app's own stem, following the
existing chain: sealed where the board can seal, and the record says which it is. On an unprovisioned board the record
is written unsealed and labelled as unsealed - that question is the owner's and is still open, so the app must not
answer it by choosing.

## The claim row

A new row, C38, `DEAUTH WATCH`, decision BUILT, evidence NONE, confirmation NONE, needs "monitor mode on the radio,
which the arbiter has to grant", why: "`hb_hal_wifi_promiscuous()` hands management frames to app_deauth.c, which counts
and classifies subtypes 12 and 10 over a rolling window and sends nothing." The row is checkable in the same way C29 is:
the prose names the call and the app, and check_claim_prose holds it to the rule that a row names no board, no pin and no
radio part.

## The gates that will hold it

| gate | what it reads | red direction |
| --- | --- | --- |
| `deauth-watch` (new host suite) | the detector driven with synthetic frames: a burst fires one finding, a second burst fires a second, a sustained flood stays one, a window with no frames reads UNMEASURED, a protected burst is flagged as an attempt | each case proved by removing the rule it covers |
| `defense-dwell` | the page's caveat sentence against the dwell constant | unchanged |
| `ui-copy` | no source identifier, no 5 GHz on the glass | the coverage sentence is the plant |
| `claim-prose` | C38's prose | a board or pin named in it fails |
| `frames` | the page on five boards, in all three states | a state drawn from a state the app cannot reach fails |

## What it must never do

- Transmit. No deauth, no beacon, no probe response, no management frame of any kind. The claim row says so in words a
  gate can read, and the effect table has no transmit effect for this app.
- Say safe. Zero frames is UNMEASURED with its duration.
- Mention 5 GHz as something it covers. The coverage line says it is absent, on every screen, in every state.
- Take the radio without the lease, or keep it after a stop.

## Open questions, none of which block this app

5 GHz (his call, and this board has no such radio); whether the ten modules he approved on 8 Dec merge or drop (his);
where signature tables live and who maintains them (matters from SURVEILLANCE WATCH onward); baselines on device or
phone (matters from ROGUE AP and MY NETWORK). DEAUTH WATCH needs none of them.
