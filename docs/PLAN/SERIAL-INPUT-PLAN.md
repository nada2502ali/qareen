# Serial input backend: plan

Follows `SERIAL-INPUT-STUDY.md` (study) and the owner's decision of 2026-12-10 08:02 (route 3, native USB CDC as a second
port). Written before any code, per the process order: study, plan, review, then implement.

**Status 2026-12-10:** the reader has landed (`interfaces/hb_hal_input_serial.c` and its header, routed from
`hb_hal_input.c` on `HB_INPUT_SERIAL`, proved by `host/tests/test_serial_input.c`). What is left is the board declaration
(t-display-s3's manifest, which also turns on the device driver), the harness feed so `delivered=` can be compared against
the keyboard backend for the same input, and the frame sweep over the other five boards. None of those needs a board on a
bench; the two-port coexistence does, and it is the one item Q622 lists as unmeasured.

## What ships

One new file, `components/qareen/interfaces/hb_hal_input_serial.c`, implementing the same three functions the other readers
implement behind `hb_hal_input.h:263-265`:

```
bool hb_hal_input_serial_present(void);
void hb_hal_input_serial_init(void);
void hb_hal_input_serial_poll(hb_input_state_t *out);
```

and `hb_hal_input.c` routes to them when the board's manifest declares `input.model: "serial"`. Nothing above the interface
changes: `hb_input_indev.c:46` keeps polling at the indev rate, the two indevs keep translating state into LVGL events, and a
board with no keys stops answering "no press available" the moment the port opens. The answer stays "no press available"
rather than a board name, which is the rule already written.

## The device side

- `hb_hal_input_serial_init()` installs the S3's USB Serial/JTAG driver (ESP-IDF 5.5 `driver/usb_serial_jtag.h`,
  `usb_serial_jtag_driver_install`, `usb_serial_jtag_read_bytes`; the exact call is confirmed at implementation, not assumed
  here), starts a small receive task, and sets the present flag only after the install returns OK.
- The receive task appends bytes to a ring buffer. `poll()` drains the ring into at most one `hb_input_state_t` per call and
  never blocks: a slow or contended port shows up as a missed poll, not as a stuck UI, which is why the coexistence question
  (study, gate 2) does not change this design.
- Three counters, because a silence must never be reported as "the press did nothing" (rule 27): bytes received, events
  produced, bytes dropped with no mapping. `HB_HOST_BUILD` exposes them the way `hb_input_indev_delivered()` already is.

## Byte to event, the whole table

| byte(s) | event |
|---|---|
| `0x20`-`0x7e` | the character itself, `pressed` for one poll |
| `\b` (0x08), `0x7f` | backspace |
| `\r` (0x0d), `\n` (0x0a) | enter, and a `\r\n` pair counts once |
| `\t` (0x09) | tab |
| `ESC [ A` / `B` / `C` / `D` | up / down / right / left |
| anything else | dropped, counted, no event |

The mapping is the keyboard's, not a new vocabulary: a serial byte has to produce the same `hb_input_state_t` the matrix and
the I2C keyboard produce, or the backend has not landed.

## The host side, so a frame can prove it

The harness already types into the reader with `HB_TYPE` and counts what arrived (`delivered=`, rule 27). The serial reader
gets its own source so the path is the serial path and not the keyboard path: `HB_SERIAL_KEYS` feeds the same ring the
device task fills, and the frame record must show the same `delivered=` count as the keyboard feed for the same input. A frame
of a typed character is worth nothing if the typing went round a different reader.

## The board

`t-display-s3` first: it has no input device at all today, so the change is one frame rather than an argument. Its manifest
gains `input: {"model": "serial"}`. The other five manifests are untouched, and a frame sweep has to show them unchanged.

## What proves it

1. `host/tests/test_serial_input.c`, in the fast set with a gate line: feeds the byte table above, asserts the event
   sequence and the three counters, and asserts that an unmapped byte increments `dropped` without producing an event.
2. The red direction first, in the tree: drop the `0x7f` row from the mapping and the suite must fail naming that byte. A
   suite that passes with the mapping broken is not a proof of the mapping.
3. A device-build check that the driver install is referenced in the image (the gate that already greps for boot evidence is
   the model), plus a boot log line naming the port, so a board with no serial says so instead of looking healthy.
4. A frame on t-display-s3 showing a character that arrived through the serial reader, and the five other boards' frames
   unchanged in the sweep.

## Not in scope, said plainly

The console is untouched and keeps UART0 (`hb_console.c:853`). No USB host, no BLE HID, no change to the two existing
indevs. The coexistence of a second CDC instance with UART0 under load is **not measured** (study, gate 2): the row and this
document say so, and the design does not depend on the answer.
