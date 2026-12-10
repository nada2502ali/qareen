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

**Decided 2026-12-10: route 3, USB CDC as a second port.** Route 1 is out because the console is the channel used when the UI
is broken: if UI input depends on the console, a broken console breaks input, and the diagnostic path and the product path
become one thing that fails together. It also puts two consumers on one port, where every keystroke is also a command line
and the console's line discipline has to be defeated to get a byte out, which is the "two things claiming one channel"
defect one layer down. Route 2 is out because it is not universal: a free pin pair exists on some boards and not others, and
the whole reason serial goes first is that it needs no new hardware on any board. Route 3 is out of the console's way, needs
no pins, and is a driver question rather than a wiring one. Smallest change was not the measure: the coupling route 1 buys
is permanent.

## Two things to settle before the file exists, both from vendor sources

1. **Which boards expose the S3's native USB peripheral and which route their USB-C through a bridge chip.** On a board
   behind a bridge there is no native CDC port and route 3 is not available on it, so the honest claim is not "works on
   every board" but "works on every board whose USB is native", with the others named. That list decides whether serial is
   the universal path or whether the t-display-s3 case needs a different fallback. The source is each vendor's own pinout
   or schematic per board, not reasoning from the part number.
2. **Whether a second CDC instance coexists with the console's UART0 on the same S3 without either losing bytes under
   load.** Measured, not assumed: the failure mode is intermittent and would surface months later as a dropped keystroke.

## Gate 1, answered: the six boards, from each vendor's own documentation

Read 2026-12-10 from the vendor pages themselves, one per board. The column that answers the question is the USB mode the
vendor documents for the board, because a board whose USB-C goes through a bridge chip cannot offer JTAG over USB.

| board | vendor page | what it documents | native USB |
|---|---|---|---|
| cardputer | https://docs.m5stack.com/en/core/Cardputer | "USB: USB OTG, USB Serial/JTAG"; build flag `ARDUINO_USB_CDC_ON_BOOT=1` | yes |
| t-deck | https://wiki.lilygo.cc/products/t-deck-series/t-deck/quick-start.html | "USB Mode: Hardware CDC and JTAG", "USB CDC On Boot: Enabled" | yes |
| t-embed | https://wiki.lilygo.cc/products/t-embed-series/t-embed/ | "USB Mode: CDC and JTAG", "Upload Mode: UART0/Hardware CDC" | yes |
| t-embed-cc1101 | https://wiki.lilygo.cc/products/t-embed-series/t-embed-cc1101/ | "USB Mode: CDC and JTAG", "Upload Mode: UART0/Hardware CDC" | yes |
| t-display-s3 | https://wiki.lilygo.cc/products/t-display-series/t-display-s3/ | "USB Mode: CDC and JTAG", "Upload Mode: UART0/Hardware CDC" | yes |
| t-watch-s3 | https://wiki.lilygo.cc/products/t-watch-series/t-watch-s3/ | "USB Mode: UART0/Hardware CDC", "USB CDC On Boot: Enabled" | yes |

All six document hardware CDC, and five of the six document JTAG over USB, which is the indicator that matters: a bridged
board cannot do it. So the claim route 3 supports is "every board in the manifest list whose USB is native", and on this
evidence that is all six, with the limit stated rather than hidden: the pages are documentation, not schematics. Two
schematics were opened and neither could settle it from text here (the Cardputer sheet returns no extractable text and the
T-Watch S3 sheet returns only a micro-USB footprint string), so the schematic check is recorded as the outstanding
corroboration rather than claimed as done. The t-watch-s3 line is the weakest of the six: its page documents "UART0/Hardware
CDC" for the USB mode, which is the same wording the other LilyGO boards use, but it is the one I would check on a schematic
first.

`safe-s3` is a manifest entry with no vendor page: it is the harness's own profile, not a board, so it is out of this table
and its keyboard path stays "no press available".

## Gate 2: cannot be measured here, and that is a blocker rather than a note

The coexistence test needs a board on a bench: UART0 console at its configured rate with the second CDC port fed at the same
time, both directions, for long enough to see a dropped byte, with a counter on each side rather than a person watching.
There is no board in this build, which is the standing condition of the whole register (rule: frames only, no glass), so the
measurement cannot be made now and must not be assumed. The test to run, when a board exists: open the console on UART0, open
the CDC port, send N bytes (N at least 10^5) from each side concurrently, and compare the received count to the sent count on
both; a single short count fails. Until that runs, the backend's design must not depend on the answer, which is why the
reader is polled by the indev at 50 Hz from a ring the driver fills rather than the reader blocking on a read.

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
