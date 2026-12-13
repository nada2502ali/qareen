# The rebase audit: what main has that the branch does not

Item 78's first step, before any of the nine Q715 commits is re-expressed on main. The question is not whether the
branch conflicts with main - it does, in nine files on its first commit alone - but which of main's work the branch
has never seen, because a rebase that ports the one dropped feature somebody noticed is how the rest go missing
without a line saying so.

## What was compared

Merge-base `0d50f06f` (a merge of origin/main into ui/sheet-launcher), main at `ce7ee728`, and
`ui/sheet-page-template` at `2bcbb9f4`. The branch carries 59 commits and 62 files since the base, +2174/-805.
Seventeen files outside `docs/` changed on both sides.

Two tests, because they answer different questions:

1. **Symbols.** Function-shaped declarations extracted from main's and the branch's copies of the four files the
   landing touches first, diffed, then each main-only name looked up in the merge-base. A name in the base and absent
   from the branch is a deletion. A name absent from the base is main's later work.
2. **Added lines.** For each shared file, the lines main added since the base (20 characters or more, so braces and
   blank lines do not count), and how many of them appear in the branch's copy. A low share means the branch's file
   was written before that work and does not carry it.

## Finding 1: the branch deletes nothing that the base had

Of the 43 symbols main has and the branch does not, **zero are in the merge-base**. Every one landed on main after the
cut. The branch is not a fork that removed main's work; it is a fork that has not seen it. The distinction decides the
rebase: nothing has to be argued back from the branch, and everything has to be re-expressed against main.

The 43, by where they live on main: `hb_settings_notice_tick`, `hb_ui_settings_notice`,
`hb_ui_settings_notice_text`, `hb_ui_settings_press` (Q834's notice); `hb_ui_refusal_code`,
`hb_ui_refusal_sentence`, `refusal_words`, `footer_is_a_refusal`; `hb_screen_recovery_action`,
`hb_screen_recovery_meaning`, `hb_screen_recovery_word`, `recovery_words`; `hb_caps_title`,
`hb_caps_section_gated`, `hb_caps_section_needs`, `hb_caps_section_refused`, `caps_list`, `caps_gated`,
`caps_refused`; `hb_app_mission_trust_state`, `hb_app_mission_trust_line`, `hb_app_mission_row_words`,
`hb_app_mission_trusted_prefix`, `hb_app_mission_unprovisioned_words`, `mission_state_expect`, `mission_state_absent`;
`hb_app_wifi_scan_row`, `hb_app_wifi_mode_chip`, `wifi_row`, `wifi_mode` (moved, still in the branch's tree);
`hold_radio_from_env`, `scene_force`; and the harness names `absent_for`, `drive_log_open`, `page_hidden_measure`,
`ph_collect`, `ph_still_cut`, `plant_unscrollable`, `press_rows`, `region_index`, `scroll_ancestor`, `sensor_row`,
`settings_notes`, `shown_under`.

## Finding 2: every shared file is missing most of main's work since the cut

Lines main added since `0d50f06f`, and how many of them appear in the branch's copy of the same file:

| file | main's added lines | present in the branch |
| --- | --- | --- |
| host/render/main_render.c | 791 | 62 |
| components/qareen/src/ui/hb_ui.c | 269 | 51 |
| host/render/sweep.sh | 118 | 2 |
| components/qareen/src/apps/app_terminal.c | 112 | 3 |
| components/qareen/src/apps/app_wifi.c | 93 | 2 |
| components/qareen/interfaces/hb_hal_host.c | 56 | 1 |
| components/qareen/src/ui/screen_settings.c | 55 | 4 |
| components/qareen/src/ui/screen_home.c | 43 | 2 |
| host/render/stubs.c | 21 | 1 |
| components/qareen/src/ui/hb_widgets.c | 18 | 5 |
| components/qareen/src/ui/hb_screens.h | 8 | 0 |
| components/qareen/src/ui/hb_theme.h | 7 | 0 |
| components/qareen/src/apps/app_ble.c | 5 | 0 |
| components/qareen/src/ui/hb_ui.h | 5 | 0 |
| components/qareen/src/apps/app_subghz.c | 4 | 0 |
| components/qareen/src/ui/hb_widgets.h | 4 | 0 |
| components/qareen/src/ui/screen_lock.c | 1 | 0 |

So no file is a clean patch target. The nine commits are not cherry-pickable as they stand: each has to be
re-expressed against main's copy of every file it touches, and the sweep of the result is the only thing that says
whether the re-expression kept main's behaviour.

## The four files the landing touches first, entry by entry

**components/qareen/src/ui/screen_settings.c.** main is 476 lines and carries Q834's notice: `s_refuse`,
`s_refuse_short`, `hb_settings_notice_tick` at line 187, and the `hb_ui_settings_notice` call at line 246. The branch
is 363 lines, rebuilt on `hb_sheet_page_begin`/`hb_sheet_page_foot`, and has none of the four names. *Outcome: port.*
Three pieces on the template page: the notice row above the body scroller, the six-second tick wired into the sheet
page's timer, and the setter call kept where the refusal is set. Proof is a frame on the boards where the notice
appears, not the presence of the code.

**components/qareen/src/ui/hb_screens.h.** main declares the three notice names; the branch declares
`hb_settings_group_enter` and `hb_settings_group_leave` (Q707). *Outcome: keep main's three and add the branch's two
beside them.* Nothing is dropped on either side.

**components/qareen/src/ui/screen_home.c.** No symbol is lost, and the template builder merged clean on the first
cherry-pick attempt, so the builder is additive. But only 2 of main's 43 added lines are in the branch's copy: the
copy work is not there. Strings main added since the cut and absent from the branch include `NO TURN`, `APPS 1-3`,
`PAGE 1 OF 5 - 13 APPS`, `PRESS ARROWS` and `TURN PAGE`. *Outcome: keep main's copy; add the template's builder and
its call sites.* A symbol-only audit would have called this file clean.

**host/render/main_render.c.** 40 main-only names and 62 of 791 added lines. main keeps the sweep loop inline in
`main()` with Q769's named-scene filter inside it; the branch extracted the loop into `run_scenes(bool reverse)`. The
branch's scenes for screen 23 are the part the landing needs, and they are additive. *Outcome: write screen 23's
scenes against main's inline loop; the refactor, Q704 and Q707 stay in item 78.*

## What this makes the rebase

Not nine applications of a patch, but nine re-expressions, each with a file list, each resolved against main's copy,
and one sweep at the end quoted over the rebased tree. The audit above is the list; the entries marked *port* are the
work, and the entries marked *keep main's* are the rule for every conflict that follows.

## app_terminal.c: the one file still at main's version

It is not a conflict to pick a side on. Both sides rewrote the console page. main's side is `view()` with
`in_press_cb`/`in_ready_cb`, a panel whose title is `NULL` (Q706: a title that says "permission checked" before anything
has run reports a check as if it were a result), the bar check under Q537, and the field-inside-the-body rule that came
from a frame reading "HB SHELL" with "hello" through it on a 240x135 panel. The branch's side is the sheet's console
page: `prompt_update`, `run_selected`, `pick_key_cb`, and the command list the tree actually has, with the turn-and-press
row that names the selection.

The resolution is the branch's page with main's three decisions carried into it: no title, the bar check where the bar
stays, and the field in the body rather than as a sibling at the bottom of the page. Then two frames, one on a 240x135
panel because that is where the overlap was measured, and one on a 320 px panel for the long form of the row. Nothing
else in the file is in dispute.
