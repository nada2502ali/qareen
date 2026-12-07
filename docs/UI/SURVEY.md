# Pixel-level survey of the firmware class

Read from source, not from blog posts. Every claim below has the file it came
from. Clones were shallow, so line numbers drift; paths are stable.

| firmware | UI stack | evidence |
|---|---|---|
| Bruce | Arduino + TFT_eSPI, everything hand-drawn | `src/core/main_menu.cpp` (`drawGridCell`), `src/core/display.cpp` (`drawRoundRect`) |
| ESP32 Marauder | TFT_eSPI + Adafruit GFX FreeFonts | `esp32_marauder/configs.h` (`MENU_FONT &FreeMono9pt7b`), `MenuFunctions.cpp` |
| Flipper Zero (official, Momentum, Unleashed) | own canvas API on u8g2, 1-bit, 128x64 | `applications/services/gui/canvas.c`, `elements.c`, `modules/menu.c` |
| Meshtastic | line-oriented text renderer plus a small hand-rolled menu/banner layer | `src/graphics/ScreenFonts.h`, `src/graphics/draw/MenuHandler.cpp` |
| LilyGo T-Embed CC1101 examples | LVGL, vendor port | `examples/lvgl_test/lvgl_test.ino` (`lv_init`, `lv_port_disp_init`, `lv_demo_benchmark`) |
| M5Stack Cardputer UserDemo | M5GFX (a LovyanGFX derivative) plus its own app framework | `components/M5GFX/src/M5GFX.h`, `main/` |

## Flipper: the strongest small-screen discipline

Fonts are declared with their cell metrics in one table, `canvas.c`:

```
FontPrimary   leading 12 / min 11 / height 8  / descender 2
FontSecondary leading 11 / min  9 / height 7  / descender 2
FontKeyboard  leading 11 / min  9 / height 7  / descender 2
FontBigNumbers leading 18 / min 16 / height 15 / descender 0
```

Four sizes, four roles, nothing else. On a 64 px tall screen `FontPrimary`
gives five lines of text and the whole UI is built on that line height.

`elements.c` is where the character comes from:

- progress bar: 11 px tall, a 3 px rounded frame, fill inset by 1 px, and the
  label drawn in `ColorXOR` so it inverts itself over the fill
- scrollbar: 3 px wide, a 1 px dot every 2 px for the track, a solid block for
  the thumb
- bottom button (`elements_button_center`): a 12 px filled block, the label and
  a 7x7 icon drawn inverted inside it, and a three-step staircase of single
  pixels on each side that reads as an angled bracket. That staircase is the
  single most recognisable detail in the whole UI and it costs six pixels.
- menu items sit on a 22 px pitch (`modules/menu.c`, text at y = 14, 36, 58),
  so three items fill the screen and the label never wraps

Momentum and Unleashed ship the same `applications/services/gui` files with the
same widget set; their contribution is icons, animations and more apps, not a
different layout language.

## ESP32 Marauder: a text grid, measured in characters

`configs.h` for the 240x135 mini build defines the whole geometry:

```
CHAR_WIDTH 6
SCREEN_WIDTH TFT_HEIGHT          // 240 in landscape
SCREEN_HEIGHT TFT_WIDTH          // 135 in landscape
STANDARD_FONT_CHAR_LIMIT TFT_WIDTH/6   // 22 characters per line
STATUS_BAR_WIDTH SCREEN_HEIGHT/16      // 8 px
MENU_FONT &FreeMono9pt7b
```

Layout is derived from the character cell, not from padding: 22 characters
across, an 8 px status bar, a 48 px fixed top area. Selection is a filled
rectangle in the item's colour with the text drawn in black
(`MenuFunctions.cpp`, `fillRect(button_x, button_y, KEY_W, KEY_H, background)`
then `setTextColor(text_color, background)`), and long labels marquee rather
than truncate (`MenuMarquee.cpp`). The comment next to the font choice is
`// Winner`, which tells you the choice was made by eye against four candidates.

## Bruce: a grid of coloured cells

`main_menu.cpp` builds a grid of cells and paints the selected one as a filled
rounded rectangle inset by 1 px with radius 3, then inverts the icon and label:

```
if (selected) tft.fillRoundRect(x + 1, y + 1, _grid.cellW - 2, _grid.cellH - 2, 3, bgColor);
```

Labels are centred with `drawCentreString` and truncated by character count
(`maxChars = (_grid.cellW - 4) / (LW * _grid.labelSize)`), and the scrollbar is
a 3 px track with a thumb (`drawGridScrollBar`). Colours come from
`bruceConfig.bgColor` / `priColor`, so the theme is two colours and a radius.
`display.cpp` uses `drawRoundRect` for every box, which is what gives Bruce its
soft, phone-like look.

## Meshtastic: text lines, no widgets

`ScreenFonts.h` fixes three faces and their heights in comments:
`ArialMT_Plain_10 // Height: 13`, `ArialMT_Plain_16 // Height: 19`, plus a 24.
The UI draws line after line into a text buffer, and menus are a small
hand-rolled "banner options" list (`draw/MenuHandler.cpp`). It is the least
designed of the group and the most legible at 128x64, because it never tries to
draw a box.

## LilyGo and M5Stack vendor examples

The T-Embed CC1101 example is a straight LVGL port (`lv_port_disp_init` with the
panel's own init sequence), so LVGL on a 170x320 ST7789 is a solved problem on
that board. The Cardputer demo goes the other way: M5GFX, a LovyanGFX
derivative, drawing into an `M5Canvas` with its own app framework. Both vendors
ship the panel drivers we need, in both styles.

## What is worth learning, and what is simply old

Worth taking:

1. A type scale of four fixed bitmap sizes with declared cell metrics, and
   layout arithmetic derived from the cell height (Flipper, Marauder).
2. Inverse video as the primary selection signal. It costs one fill and is
   legible at any distance (all four).
3. One-pixel rules as the only divider. Nobody in this class draws a card.
4. A bottom bar of labelled actions instead of a nav bar with icons only
   (Flipper's three buttons; Marauder's key hints).
5. Drawing from data at runtime (bars, sparklines, waterfall) rather than
   scaling bitmaps.
6. Small marks that carry identity: Flipper's bracket staircase, Marauder's
   8 px status bar, Bruce's 3 px scrollbar.

Old or wrong for us:

1. Rounded corners and soft fills (Bruce): they read as a phone app, and the
   user rejected exactly that look.
2. Marquee scrolling labels (Marauder): it hides information and costs a timer
   per row. Truncate, or design labels that fit.
3. A 6 px character grid with a 9 pt proportional font (Marauder): the font and
   the grid disagree, which is why the char limit is an estimate.
4. Monochrome 1-bit as a hard constraint (Flipper): our panels are colour, and
   one accent is worth more than another grey level.
5. Five font sizes including a keyboard face (Flipper): four is enough, and the
   keyboard should use the body size.
