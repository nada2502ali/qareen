# Q482 closed - the install press must name the token it is about to install

Status: plan. Nothing in this document is implemented yet.

## The row

`install_cb()` (app_mission.c:286) reads a fixed filename: `%s/inbox/token.qrt`, and only if that is absent
`%s/tokens/token.qrt` (:296-301). Two consequences, and they are the row:

- an upload that arrives under any other name changes nothing on the press, because the press does not look for it;
- whatever arrived last under that name is what the press installs, so the person authorising a token is never
  shown which token they are authorising. The gate record then carries their confirmation of a file they did not
  choose.

The row closes when the press shows the name of the file it is about to install and the person confirms that name.

## What the page has today

The mission page's action bar carries one TOKEN button (`hb_button_sm(bar, narrow ? LV_SYMBOL_KEYBOARD : "TOKEN",
HB_C_WARN, install_cb, NULL)` at :406) and the page draws rows plus a note (`hb_app_note`). There is one piece of
per-visit state already: `s_install_refused[128]`, the sentence a refused install leaves.

## The shape of the fix

Two presses, one name, and the name is on the glass between them.

1. The first press resolves which file it would install (inbox, then tokens), and does not install it. It records
   the file's name in `s_install_pending[]` and draws a note that carries it: `INSTALL token-3f2a.qrt? press TOKEN
   again to confirm`. The row value is the name, not a state word.
2. The second press installs only if the name it resolves now is the name recorded in `s_install_pending[]`. A
   different name (the card changed between the presses) is not a confirmation of the first: the pending name is
   replaced and the note shows the new one, so a person who confirmed one token cannot install another by timing.
3. Anything that leaves the page or starts another action (a new scope, a rebuild for another reason) clears the
   pending name, so a confirmation cannot survive the visit that gave it.
4. The first-use path (`hb_trust_state() == HB_TRUST_UNPROVISIONED`, `first_use_begin()`) is untouched: it reads
   and shows the token and the key before anything is trusted, and that path already asks the person to confirm.

## What it does not do

It does not change which filenames the page will consider. A directory listing of `inbox/` is a bigger change and
belongs to the file-transfer page; this row is about the press telling the truth about the one file it names.

## How it is proved

The harness gets one probe, `installprobe`, that opens the mission page and presses the TOKEN button twice, printing
the note and the row between the presses. The red direction is the pre-fix callback, which installs on the first
press and draws no name: the probe's first-press line must show a pending name and no install, and its second-press
line the install. A second probe run with a different file written between the presses must show the pending name
replaced rather than an install.

Nothing here is measured on a board; the storage in the harness is the stub filesystem, and the probe says so.
