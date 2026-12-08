# Every place a string is measured one way and cut another

The defect in `fit_name` was not that it counted bytes. It was that it measured in pixels and cut in bytes, and
that the two agreed only while every character was one byte. This is the list of every other place that does the
same thing, what each one keeps, and which end it should keep when the string may be right to left.

Two questions per site, and they are different questions:

- **Does it split a character?** A cut at a byte offset that is not a character boundary leaves a fragment no
  font can draw and, in a filename, a name that is not valid UTF-8 on the card.
- **Does it keep the right end?** Every site here keeps the head and drops the tail. For a filename that is the
  wrong end: the extension is the part that says what the file is, and it is the part a person reads first. Under
  right-to-left it is the wrong end twice over - the meaningful end of an Arabic name is the end a head-cut
  throws away first.

Four rows are fixed now: `fit_name`, the shared fitter, the artifact filename and the scope fields, all through one
helper. The rest stay listed, with the reason they are not cut the same way.

| Site | Measures | Cuts | Splits a character today? | Keeps | Right end for RTL? |
|---|---|---|---|---|---|
| `apps/app_files.c` `fit_name` | pixels (`lv_txt_get_size`) | bytes (`%.*s`) | no - boundary guard added, and the extension is kept whole | head + extension | no: the stem's tail is dropped |
| `ui/hb_widgets.c` `hb_fit_line` | pixels (`lv_text_get_width`) | bytes, backing off continuation bytes | no | head + ellipsis | no: the ellipsis belongs at the other end |
| `ui/hb_toolkit.c` `hb_text_fit` | pixels (`hb_text_w`) | bytes, preferring a space, else any byte index | fixed: the length goes through `hb_utf8_prefix` | head + ellipsis | no |
| `core/hb_scope.c:99-109` scope name, cidr, operator, case id | nothing | fixed byte widths, now through `hb_utf8_prefix` | fixed | head, and head is right: the distinguishing part of a case id or a cidr is at the front | no, by decision |
| `core/hb_effect.c:17-18` kind, value | nothing | fixed byte widths (`%.15s`, `%.63s`) | **yes** | head | no |
| `core/hb_evidence.c:625` artifact filename | nothing | stem to the first dot or 16 bytes, then the digest; the stem now goes through `hb_utf8_prefix` | fixed | head, and the digest beside it is what makes the name unique | no, by decision |
| `core/hb_baseline.c:20`, `core/hb_console.c:331,349` SSID | nothing | 32 bytes | possible - an SSID is a byte string, so a cut is legal but a multi-byte one is split | head | n/a (byte field, not text) |
| `apps/app_defense.c:124` SSID copy | nothing | `strncpy(..., 32)` with an explicit terminator | possible, as above | head | n/a (byte field) |
| `ui/hb_ui.c:1218` log line | nothing | `%.10s  %.60s` | yes, in the message | head | no |
| `core/hb_store.c` `hb_store_name_ok` | nothing | rejects instead of cutting: only ASCII letters, digits, `.`, `-`, `_` | no | n/a | n/a |

## The one that is not a cut but belongs on the list

`hb_store_name_ok` refuses any name that is not ASCII. A file whose name is Arabic can be listed on the Files
page and cannot be addressed by the store by that name. That is a policy, not a truncation, and it is the same
defect class seen from the other side: the product assumes one byte per character in the places that touch names.

## The fixes, and what each one keeps

`hb_utf8_prefix(const char *s, size_t n)` returns the largest length not greater than `n` that ends on a character
boundary. It is a `static inline` in `core/hb_utf8.h` on purpose: a translation unit would put a link dependency on
every suite that compiles a scope or an evidence writer, and a deps line is a hand-written list that goes stale.

- **The shared fitter** (`hb_text_fit`) keeps the space preference and applies the helper to the length it chose.
  Every page that fits text through it stops being able to cut a character. Proven by `test_utf8` and by the frames
  the sweep renders through it.
- **The artifact filename** keeps the head of the stem - the digest beside it is what makes the name unique - and
  loses only whole characters. Proven in both directions: against the pre-fix cut, `test_evidence` fails with "no
  artifact name is a fragment" (91 passed, 1 failed); with the fix, 92 passed, 0 failed.
- **The scope fields** keep the head, by the decision above, and they are proven end to end by `test_scope_token`:
  it mints a signed token carrying a name the field cannot hold, installs it through the real door, and asserts the
  stored name is whole characters and a prefix of the one signed. Against the scope before `af8c1be` it fails three
  checks; with it, seven pass. That suite also found the second half of the rule: a field truncated elsewhere
  arrives as a string whose last character is half there, so `hb_utf8_prefix` measures the complete length first
  (`hb_utf8_complete`) and never returns a fragment it was handed.

## What a fix looks like, when it is time

One helper, `hb_utf8_prefix(const char *s, size_t n)`, returning the largest length not greater than `n` that
ends on a character boundary, used by every site above. The head/tail question is a separate decision per site
and is not answered by the helper: `fit_name` keeps the extension today and that is the right shape for a
filename in either direction, while the scope and effect fields would need the tail kept and an ellipsis at the
front for right-to-left.

Neither is tonight's work. What this list measures: every row above except `fit_name` and `hb_fit_line` can split
a character when the string is not ASCII, `hb_evidence.c` writes the result to the card as a filename, and every
row that keeps anything keeps the head.
