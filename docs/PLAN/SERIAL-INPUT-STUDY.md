# Serial input backend: study

Started 2026-12-10 by the owner's order, after the queue document was corrected (item 9 walked past without a plan, serial
ahead of it). This is the study step; no code yet.

## What exists, read from the tree

The input reader is one interface of three functions, `components/qareen/interfaces/hb_hal_input.h:263-265`:

```
bool hb_hal_input_present(void);
void  hb_hal_input_init(void);
void  hb_hal_input_poll(hb_input_state_t *out);
```

`hb_input_indev.c:46` polls it at the indev rate (about 50 Hz) and turns the state into LVGL keypad and encoder events
(`hb_input_indev_init` at :265 returns early when `hb_hal_input_present()` is false, which is what "no press available"
means today). One implementation file, `interfaces/hb_hal_input.c`, carries all the board-specific readers behind that
interface: the quadrature encoder and its switch, the Cardputer 8x7 keyboard matrix through a 74HC138, and the T-Deck
keyboard over I2C at 0x55. So the interface is already the right shape for a fourth reader, and a serial backend adds no new
concept to the product: it is one more way for a person to say what they did.

## What one backend file looks like

A new `components/qareen/interfaces/hb_hal_input_serial.c` that implements the same three functions and nothing else:

- `hb_hal_input_serial_init()` installs the UART driver (or attaches to the one the console already installed) and sets a
  flag; `hb_hal_input_present()` answers from that flag, so a board with serial and no keys stops saying "no press
  available" the moment the port opens.
- `hb_hal_input_serial_poll()` drains the RX ring, maps bytes to the same key events the keyboard produces: printable
  characters to a character event, `\b` to backspace, `\n`/`\r` to enter, `\t` to tab, and the escape sequences for the
  four arrows to the same directional events the encoder emits. Nothing above the interface changes.
- The board profile picks it: a board with no key reader and no encoder declares `input: serial`, and `hb_hal_input.c`
  routes the three functions there. The rule stays the one already written: the answer is "no press available", never a
  board name.

## The open decision, and it is the first one

`hb_console.c:853` calls `uart_vfs_dev_use_driver(UART_NUM_0)`, so the console already owns the UART a serial input backend
would want. Three ways out, and the study does not choose between them yet:

1. Read from the console's own driver (`uart_read_bytes` on UART_NUM_0) with the console keeping its line discipline. One
   port, no second driver, but the two consumers have to agree who eats a byte.
2. A second UART on a free pin pair, which only some boards have.
3. USB CDC as a second port on the S3, which is a different driver and a different set of boards.

Whichever is chosen, the decision goes in `docs/DECISIONS.md` before the file exists.

## Which board first

`t-display-s3`, because it is the board with no input device at all: today it says "no press available" on every screen, and
it is the board the owner named when the rule was written. It is also the board where the change is visible in one frame
rather than argued.

## What proves it

The host harness already types into the reader (`HB_TYPE`, `HB_DRIVE`, `HB_DRIVE_KEY`) and counts what arrived
(`hb_input_indev_delivered`, rule 27). A serial backend is provable the same way: the harness feeds bytes to the serial
reader instead of the keyboard, and the frame record must show the same `delivered=` count. The device build must show the
UART driver installed and the reader present on the t-display-s3, and the other four boards must be unchanged, which is a
frame sweep rather than a claim.
