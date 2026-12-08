# The row that shows boxes: an ASCII alias for a name the face cannot draw

## The state

The listing is right now: a name in Arabic no longer ends the directory. But the face the Files page draws with
has no Arabic glyphs, so the row shows missing-glyph boxes and the renderer logs the codepoint it could not
draw. A person reading that page sees something that looks like corruption rather than a name they typed.

The filesystem already keeps a second name for that entry: the 8.3 alias, ASCII by construction, generated for
exactly this case. `FILINFO.altname` carries it, filled by `f_readdir` (ff.c:2667-2720). An alias exists for
every long name on FAT.

## The shape, after the research changed the premise

The first plan was to show the 8.3 alias. That is wrong, and the source says why: the alias is generated
through the same codepage that cannot represent the name, so every such character becomes an underscore
(ff.c:2957-2958 - `wc == 0` or an illegal character becomes `_` with `NS_LOSS`). The alias of an Arabic name is
`______~1.PCA`: ASCII, safe, and not a name. Twelve rows would differ only in the digit. A row that looks like
a bug to avoid a row that looks like a bug is not a fix.

So the row carries what is actually true about the entry, and nothing invented:

- `hb_hal_storage_alias(const char *dir, const char *name, char *out, size_t n)`: the 8.3 alias, or false.
  It belongs in the HAL because it is the only layer that may open the volume the driver owns. Device reads
  `FILINFO.altname` through `f_opendir`/`f_readdir` on the volume's first drive; the lookup is best effort and
  answers false for exFAT (no short names), an unmounted volume, or a directory that will not open.
- Host: no volume keeps a short name, so the host builds the one the driver would, by the same rule, so the
  frame can reach the state. It is the harness's answer, not a card's.
- `app_files.c`: when `hb_text_first_missing` names a codepoint, the row shows `#N .EXT` - the entry's type and
  the sequence number from the alias, or the row's own number when there is no alias - and the size column is
  unchanged. The alias text itself is never shown.
- One line at the top of the body says why: "A name this face cannot draw is shown by its type and size." It is
  drawn only when at least one row needed it, and it sits at the top because a line under a scrolling list is a
  line nobody reads.

The cost, measured on the 240x135 panel: the note wraps to two lines and the body there is 22 px, so the note
takes the whole visible body and the rows sit below the fold until it scrolls. That is the same shape the other
pages use for their notes, and it is written down rather than discovered later.

## What the frame proves, and what it does not

The instrument is the one that was already failing: the UTF-8 fixture frame logged `face has no glyph for
U+062A` and the renderer refused it.

- Pre-fix red: the frame logs the missing glyph, the row's text is the Arabic name, and the renderer exits 6.
- Post-fix green: no ui line at all, the row reads `#1 .TXT` with its size beside it, the three entries behind
  it are still listed, and the page carries the line that says why.

What it does not prove: that the number in the row is the one a real card's alias carries. The host synthesizes
the alias; the device reads it from the driver through a drive-number path that cannot be exercised here, and it
falls back to numbering the hidden rows when the driver does not answer. The frame proves the row's shape, that
the fallback is taken, and that the face is never asked to draw a character it does not carry.

## The other half, which is not this item

Drawing the Arabic name itself needs glyph coverage plus contextual shaping and right-to-left layout - a font
asset and two renderer capabilities, and every layout that assumes left-to-right. That is a scoped item with
its own cost, not an extension of this one. This item exists so that a person sees a short uppercase name
instead of six boxes tonight.
