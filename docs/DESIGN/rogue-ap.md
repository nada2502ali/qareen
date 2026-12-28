# ROGUE AP: design

A2 of the defence build, the second of the ten receive-only modules (`/downloads/qareen-defence-survey-565635fd.md`
§5.2). A1 DEAUTH WATCH is in the tree (`docs/DESIGN/deauth-watch.md`); this is the next one in the survey's order.

## Why this one next, and why the order still holds

The survey orders the apps by cost against the job they answer, and A2 is the second cheapest real capability on
the board: it reuses the same promiscuous receive path A1 already holds, and it needs no part the board does not
have.

**Corrected on reading the tree properly (2026-12-27, the same evening this document was first written).** The first
version of this section said the tree had no beacon table, no SSID or BSSID type and no notion of a network
identity. That was wrong, and it was wrong because it was a claim resting on a grep for struct definitions instead
of a read of the detector. `components/qareen/src/core/hb_detect.{c,h}` already carries all of it: `hb_frame_t`
with `ssid[33]`, `bssid`, `sec`, `akm`, `transition` and `pmf`; a bounded SSID table; the three twin rules
R4a `HB_RULE_TWIN_BSSID`, R4b `HB_RULE_TWIN_SEC` and R4c `HB_RULE_TWIN_BASELINE`; a security *class* so a network
mid-upgrade is not reported as an attack; `hb_detect_baseline_add/count/list/forget`; `hb_detect_feed_raw` from a
raw frame; and a retained findings ring. `app_defense.c` already feeds it and draws some of it.

So A2 is not a new engine. What is actually missing, measured against the survey's A2 text:
- **KARMA/MANA** - no rule in `hb_rule_t` covers one BSSID beaconing for many SSIDs. That is new, and it belongs
  in `hb_detect.c` beside R4a/R4b, as `HB_RULE_TWIN_MANY_SSID` (a rule, not an app-local counter).
- **the app** - a page that presents the twin findings with the two addresses and the field that differs, in the
  states below. `app_defense.c` shows the claim, not the finding.
- **the baseline is not missing either** - `hb_detect_baseline_*` exists; A5 MY NETWORK's job is to fill it from
  the screen, which is a different piece of work and no longer a dependency of this one.

That makes A2 smaller and more honest than the survey priced it: one new rule and one page over an engine that is
already proven by `host/tests/test_detect.c`. The order still holds - it is still the cheapest next capability -
but the cost is a rule and a page, not a module.

## What the tree already has, and what is new

Already there: the promiscuous receive path and the radio lease (`hb_scanwin`, `app_deauth`), the pure-module
pattern A1 established (no LVGL, no radio, no evidence write inside the module; the app feeds it frames and draws
from it), `hb_detect.h` for shared severity, the band above the body for a verdict that must not scroll
(`hb_sheet_page_reserve` + a label in that row, the way the Wi-Fi page draws its band), and the evidence writer.

New: `HB_RULE_TWIN_MANY_SSID` in `hb_detect.c` with its cases in `test_detect.c`, and `app_rogueap.c` - the
page, its frame in the sweep, and its own suite over the rule engine rather than a second table beside it. There is
no `hb_rogueap.{c,h}`: a second table would be a second answer to a question `hb_detect.c` already answers, which
is the defect this document's first version would have shipped.

## The table

One row per BSSID, bounded at 24: address, SSID (up to 32 bytes as the standard allows), the RSN element's
presence and version, the capability field's privacy bit, the channel the frame was heard on, first and last seen,
and the beacon count. Two SSIDs per BSSID are kept for the KARMA test, bounded at 8, and the bound is stated as an
overflow rather than applied silently: a BSSID answering for more SSIDs than the table holds reads as "8 or more",
never as 8.

## The two detectors, kept apart

**TWIN.** An SSID that appears on more than one BSSID where the security or capability fields disagree, or an SSID
that appears on a BSSID that is not the one recorded for it in the baseline. The finding names the SSID, both
addresses, and the field that differs in words ("WPA2 here, WPA3 on yours"), because a confidence mark with no
reason is a mark a person cannot argue with.

**KARMA/MANA.** One BSSID beaconing for five or more distinct SSIDs. Five is named here, not buried in a
comparison: below it a repeater or a mesh node is the likelier reading, and above it no honest AP has a reason to.
This one is new code - the engine has no such rule - and it lands in `hb_detect.c` beside R4a and R4b, where the
findings ring, the severity vocabulary and the tests already are.

They share the table and nothing else. A twin is a second address for one name; KARMA is one address for many
names. Reporting them as one finding would make a mesh look like an attack.

## The baseline, and what happens without one

The trusted baseline - this person's own SSIDs and their BSSIDs - belongs to A5 MY NETWORK, which is not built. So
this app declares the interface it needs (`hb_netbaseline_lookup(ssid, out_bssid)`) and ships with the answer "no
baseline" rather than inventing a store inside itself: two apps writing the same store is how the two of them
disagree later. With no baseline the TWIN detector runs in duplicate-SSID mode only, and the page says so in words
on the screen that shows the verdict - not in a settings page, and not as an empty list.

## The states, and what makes each one false

- **LISTENING** - the lease is held and the table has at least one beacon in the window. The verdict is drawn from
  what is in the table.
- **DEGRADED** - the lease is not held, or was refused, or there is no baseline so the twin test is off. The page
  names which of those it is. No verdict is drawn in this state: a detector that is not running has no opinion.
- **UNMEASURED** - the lease is held and no beacon arrived in the whole window. It says "no beacon for 3 min on
  channel 6", never "no rogue AP". A quiet window is not a clean one, and this is the same rule A1 keeps.

## The measurement, and how each number can come out the other way

- distinct SSIDs and distinct BSSIDs: counted from the table, so they cannot disagree with the rows drawn.
- the local-address ratio is *not* here - that is A3 FAKE AP STORM's number, and mixing it in would make a storm
  read as a twin.
- the differing field: taken from the frames, printed with the two values, so a reader can check it against a
  network scanner on their phone.
- the window is 20 s for the twin check (long enough for a slow sweep to see both addresses) and the table keeps
  last-seen for minutes, because a twin that beacons once a minute is still a twin.

## The page

The verdict in the band above the body, the way A1's page does it and for the same reason: a verdict that scrolls
is a verdict a person can be looking past.

How the band is drawn, because the page and this document disagreed about it for three commits: the page reserves the
row with `hb_sheet_page_reserve(hb_sheet_say_h())` before it opens, and then draws a label in it at
`pg.body_y - hb_sheet_say_h()` - the reserved row, measured up from where the body starts - in the warn colour, with the
same width and padding as the Wi-Fi page's band. The sentence is also stored with `hb_sheet_say_note()`, which is how a
probe reads what the page is saying. Until Q15 the page did the reserve and the store and drew nothing, so the row was a
gap on the panel and the verdict existed only in the stored text; the `band-drawn` gate now reads the row the page
reserved and the text the renderer measured inside it, and fails a page that reserved a row and drew nothing in it. Body rows: the finding with its two addresses and the field that
differs, the KARMA line when it fires, the counts, and the coverage line - "2.4 GHz only: a twin on 5 GHz is
invisible to this board" - on every screen, in every state, because it is true in all of them.

## Evidence

One row per finding, written when the finding starts rather than every frame: the two addresses, the SSID, the
field that differed with both values, the channel, and the window it was seen in. It goes through the writer A1, A2 and A3 share - `hb_finding_record_drain()`, once a second on the UI thread and never
in the radio callback - so an unprovisioned device writes it unsealed and says so (Q13, Q877).

## The claim row

A register row opens with the survey's own claim: "MYNET seen from 3c:...:a1, not your AP, WPA2 while yours is
WPA3", and closes when a frame shows the page drawing it on an unprovisioned fixture and a second frame shows the
same page in UNMEASURED with the duration, with the provisioned frames unchanged.

## The gates that will hold it

`ui-copy` on the page's sentences; `callers` on the new module's functions (every one of them called, or the gate
says so by name); the sweep's five boards for the app's frames; `test_rogueap` for the detectors, with the case
that goes red without the fix written first - a second BSSID for the same SSID with a different RSN version must
fire, and the same BSSID seen twenty times must not.

## What it must never do

Transmit. Claim coverage it does not have - the 5 GHz sentence is not optional and not conditional. Call an
unmeasured window safe. Call a mesh a KARMA attack, or a dense airspace a twin. Draw a verdict while DEGRADED.

## Open questions, none of which block this app

Whether the baseline should record the BSSID at all, given that a person's own AP can legitimately change address;
whether a TSF clock-skew confirmation is worth the minutes it takes; whether KARMA's five should be four.

## Implementation note (measured, not yet built)

Read off `hb_detect.c` at 61b9d586 so the next run starts from the real structures rather than from this
document's prose:

- The SSID table is `ssid_ev_t s_ssid[MAX_SSID]` with `s_ssid_n` rows, keyed by `(ssid, bssid)`, each carrying
  `named`, `cls`, `pmf`, `last_seen`, `chan` and four per-rule fired flags. Rows are found by `strncmp` on the
  SSID and `mac_eq` on the BSSID (`hb_detect.c:457-460`), and freshness is `in_window(ts, last_seen, W_TWIN_MS)`.
- The twin rules fire inside one function over that table: R4a at `:600`, R4b at `:617`, R4c just after, each
  guarded by its own fired flag so one sighting is one finding.
- `hb_rule_name` (`:768`) and `hb_rule_sentence` (`:808`) are switches over `hb_rule_t` and both need the new case,
  or the finding has no name and no sentence to draw.
- **KARMA is a count over rows that are already there**: distinct `named` rows with `mac_eq(bssid, f->bssid)` and
  `in_window(last_seen, W_TWIN_MS)` - five or more fires. It needs no second table and no new storage except a
  fired flag per BSSID, bounded like `s_dbss`, cleared in `hb_detect_reset`.
- The case that goes red first, in `host/tests/test_detect.c` beside the twin cases at `:280-321`: five beacons from
  one BSSID with five different SSIDs must fire `HB_RULE_TWIN_MANY_SSID` once, and five beacons from five BSSIDs
  with five different SSIDs must not fire it at all - the second is the case that separates KARMA from a dense
  neighbourhood, and it is the one that would pass silently if the count were taken per SSID instead of per BSSID.
