# The row that shows boxes: an ASCII alias for a name the face cannot draw

## The state

The listing is right now: a name in Arabic no longer ends the directory. But the face the Files page draws with
has no Arabic glyphs, so the row shows missing-glyph boxes and the renderer logs the codepoint it could not
draw. A person reading that page sees something that looks like corruption rather than a name they typed.

The filesystem already keeps a second name for that entry: the 8.3 alias, ASCII by construction, generated for
exactly this case. `FILINFO.altname` carries it, filled by `f_readdir` (ff.c:2667-2720). An alias exists for
every long name on FAT.

## The shape

- `hb_hal_storage_short_name(const char *dir, const char *name, char *out, size_t n)`: the 8.3 alias for one
  entry, or false when there is none. It belongs in the HAL because it is the only layer that may open the
  volume the driver owns.
- Device: FatFs is already in the component's REQUIRES, so the implementation opens the directory with
  `f_opendir` and walks it with `f_readdir` until `fname` matches, then returns `altname`. `altname` is empty on
  exFAT, which has no short names; that is the false case, not an error.
- Host: there is no alias on ext4. The host implementation synthesizes one by the documented rule (uppercase,
  8 characters, `~n` for the tail, 3-character extension) so the frame can reach the state at all.
- `app_files.c`: before fitting the label, if `hb_missing_glyph(name)` names a codepoint, the row shows the
  alias instead. The alias is ASCII, so it draws, and the folder still tells the truth about what it holds.

## What the frame proves, and what it does not

The instrument is the one that is already failing today: the UTF-8 fixture frame logs `face has no glyph for
U+062A` and the renderer refuses it. After the change the same frame must log nothing, and the row must carry
the ASCII alias where the Arabic name was.

- Pre-fix red: the frame logs the missing glyph, and the row's text is the Arabic name.
- Post-fix green: no ui line, the row carries the alias, and the three entries behind it are still listed.

What it does not prove: that the alias on a real card is the one the frame shows. The host synthesizes it; the
device reads it from the driver. The frame proves the row's shape and that the fallback is taken, not the
alias's exact text on a card.

## The other half, which is not this item

Drawing the Arabic name itself needs glyph coverage plus contextual shaping and right-to-left layout - a font
asset and two renderer capabilities, and every layout that assumes left-to-right. That is a scoped item with
its own cost, not an extension of this one. This item exists so that a person sees a short uppercase name
instead of six boxes tonight.
