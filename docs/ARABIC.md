# Arabic on the device: the plan

The row's condition, in the owner's words: Arabic renders **shaped rather than unjoined at a legible size** on the boards
that will show it, and **the font cost is stated against the smallest app partition** rather than assumed. He chose bpp4
at 12:51 on Dec 12 by delegating it ("والباقي اعمل الصح"), so bpp1 is settled and not reopened.

Nothing here has run on hardware. Every frame below is a host render, captioned as such.

## What the tree has today

| fact | where | state |
| --- | --- | --- |
| BIDI off | `sdkconfig:2964` `# CONFIG_LV_USE_BIDI is not set` | off |
| Arabic shaping off | `sdkconfig:2965` `# CONFIG_LV_USE_ARABIC_PERSIAN_CHARS is not set` | off |
| host harness | `host/render/lv_conf.h` | neither flag present, so the harness cannot draw a shaped string either |
| shaping only on the formatted path | `components/lvgl/src/misc/lv_text.c:418`, inside `lv_text_set_text_vfmt` | `lv_label_set_text` never shapes; the tree has 6 `set_text_fmt` sites |
| shaping output | `components/lvgl/src/misc/lv_text_ap.c` | maps base letters to presentation forms (U+FE70..U+FEFF) |
| the faces | `components/qareen/src/ui/fonts/` | `hb_12`, `hb_14`, `montserrat_5`, `montserrat_7`; none carries an Arabic glyph |
| the generator | `tools/gen_font.py` | fontTools + Pillow, 4 bpp, committed output, never run by the build; today a contiguous cmap over 0x20..0x7E plus two extras |
| a real screen that shows network names | `components/qareen/src/apps/app_wifi.c:630` | draws the scan list's SSIDs with `hb_label`, which does not shape |
| the harness's networks | `components/qareen/interfaces/hb_hal_host.c:83` | six Latin SSIDs under `HB_FAKE_APS` |

## The four parts

**1. The flags, in both builds.** `CONFIG_LV_USE_BIDI=y` and `CONFIG_LV_USE_ARABIC_PERSIAN_CHARS=y` in `sdkconfig` (the
device), and `LV_USE_BIDI 1` / `LV_USE_ARABIC_PERSIAN_CHARS 1` in `host/render/lv_conf.h` (the harness). The harness has to
have them or the frame that proves the shaping cannot be drawn, and a check that cannot draw the thing cannot check it.
`sdkconfig.defaults` gets them too, so a regenerated sdkconfig keeps them.

**2. The face, beside the Latin ones and not replacing them.** `tools/gen_font.py` learns to take an explicit codepoint
set and a size, and generates `lv_font_hb_ar_14.c` at 4 bpp from the Noto Naskh Arabic face that already sits in the
vendored LVGL tree (`components/lvgl/demos/multilang/assets/fonts/NotoNaskhArabic-SemiBold.ttf`) - no new asset is added to
the repository, and the face is OFL 1.1, which permits subsetting and embedding; the generated file carries the
attribution in its header. The set is the base letters the shaping reads plus every presentation form it can emit, taken
from `lv_text_ap.c`'s own table rather than from a guess.

**3. One real screen.** The Wi-Fi scan list. One of the harness's six networks gets an Arabic SSID - a network named in
Arabic is an ordinary thing to see in a scan - and that row is drawn through the formatted path with the Arabic face, so
what the frame shows is the product's own list drawing a real string rather than a demo label. The label keeps Latin
digits: the channel and dBm columns are numbers and stay as they are.

**4. The check.** `host/tests/check_arabic_shape.py`, a gate: render the Wi-Fi scan scene and read the frame record's
text list. Three assertions, each of which can fail:

- the Arabic string recorded is **not equal** to the raw codepoint sequence handed in, and it carries at least one
  codepoint in U+FE70..U+FEFF - that is what shaped means, and it fails on a tree where the flags are off;
- a Latin string on the same frame is **unchanged** - shaping that mangles Latin is not a pass;
- the row's width in the record matches a shaped run rather than the sum of isolated forms, so a face that has the
  presentation forms but not the joining is not mistaken for shaping.

**Cost, against the smallest app partition.** The partition table's smallest app slot is the number to measure against,
not the flash size. The figure goes in this file and in the row when the face is generated: bytes of the new face, and
what fraction of that slot it is.

## What is deliberately not in this pass

- **No patch to the vendored library.** `lv_bidi_letter_is_weak` gets its own register row. Editing `components/lvgl` is
  out of bounds by standing instruction.
- **No static labels.** LVGL does not process `lv_label_set_text`, so a string that never changes cannot be shaped; the
  tree has 38 dynamic uses and zero static, and that stays true.
- **No Latin-digit change.** Numbers in the UI stay Latin digits; the row says so and nothing here touches it.
