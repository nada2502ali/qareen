#include "hb_hal_input_serial.h"
#include <string.h>

/* The device driver is written and compiled only for a build that declares a serial board (HB_INPUT_SERIAL_DEVICE), which
 * no manifest does yet: the board declaration lands with the manifest change, and until then every board keeps the reader
 * it has. Saying that here rather than leaving it to a reader of the build files is the point of the guard. */
#if !defined(HB_HOST_BUILD) && defined(HB_INPUT_SERIAL_DEVICE)
#include "driver/usb_serial_jtag.h"
#endif

#define SERIAL_RING 512

static unsigned char s_ring[SERIAL_RING];
static unsigned s_head, s_tail;
static bool s_present;
static unsigned s_bytes, s_events, s_dropped;
static int s_esc;          /* 0: none, 1: after ESC, 2: after ESC [ */
static bool s_cr;          /* a CR was taken; a following LF is the same key */

static void ring_push(unsigned char c)
{
    const unsigned next = (s_head + 1) % SERIAL_RING;
    if (next == s_tail) { s_dropped++; return; }   /* the ring is full: a lost byte is counted, not hidden */
    s_ring[s_head] = c;
    s_head = next;
    s_bytes++;
}

static int ring_pop(void)
{
    if (s_tail == s_head) return -1;
    const int c = s_ring[s_tail];
    s_tail = (s_tail + 1) % SERIAL_RING;
    return c;
}

void hb_hal_input_serial_feed(const char *bytes, size_t n)
{
    for (size_t i = 0; i < n; i++) ring_push((unsigned char)bytes[i]);
}

void hb_hal_input_serial_init(void)
{
    s_head = s_tail = 0;
    s_bytes = s_events = s_dropped = 0;
    s_esc = 0;
    s_cr = false;
#if !defined(HB_HOST_BUILD) && defined(HB_INPUT_SERIAL_DEVICE)
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    s_present = usb_serial_jtag_driver_install(&cfg) == ESP_OK;
#elif defined(HB_HOST_BUILD)
    /* The host has no port to open. The reader is present because it was asked to read, which is the same answer the
     * harness gives for the other readers: present means "there is something to read from", not "a board is attached". */
    s_present = true;
#else
    /* A device build without the USB CDC driver compiled in has no port to read from, and says so. Answering "present"
     * here would claim a control surface the board does not have - the same lie as a board name where the honest answer
     * is "no press available". */
    s_present = false;
#endif
}

bool hb_hal_input_serial_present(void) { return s_present; }

void hb_hal_input_serial_counts(unsigned *bytes, unsigned *events, unsigned *dropped)
{
    if (bytes) *bytes = s_bytes;
    if (events) *events = s_events;
    if (dropped) *dropped = s_dropped;
}

/* One event per poll, so the indev sees a sequence rather than a burst that it would have to queue itself. The table is
 * the keyboard's vocabulary, not a new one: a byte has to produce the same state the matrix and the I2C keyboard produce,
 * or the backend has not landed. */
void hb_hal_input_serial_poll(hb_input_state_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!s_present) return;

    for (;;) {
        const int c = ring_pop();
        if (c < 0) return;

        if (s_esc == 1) {
            s_esc = (c == '[') ? 2 : 0;
            if (s_esc == 0) s_dropped++;
            continue;
        }
        if (s_esc == 2) {
            s_esc = 0;
            switch (c) {
            /* Up and down are whatever the board's own indev consumes: a board with keys takes a discrete key, a board
             * whose only surface is a wheel or nothing takes a detent. Emitting the key on an encoder board delivers an
             * event that no indev reads - measured on t-display-s3, where the arrow arrived (delivered=2 of n=0) and moved
             * nothing, because its indev is an encoder. */
            /* Up and down carry both vocabularies, because the board decides which indev exists: a board with keys reads
             * the discrete key, a board whose only surface is a wheel reads the detent. Measured on t-display-s3, whose
             * indev is an encoder: the key alone was delivered (delivered=2 of n=0) and moved nothing, and the detent moves
             * focus (what=focus, stepped=1). A board that had both indevs would see the event twice, which is why no
             * manifest declares both. */
            case 'A':
            case 'B':
                out->key = (c == 'A') ? HB_KEY_PREV : HB_KEY_NEXT;
                out->ticks = (c == 'A') ? -1 : 1;
                s_events++;
                return;
            case 'C': out->key = HB_KEY_PRESS; s_events++; return;
            case 'D': out->key = HB_KEY_BACK;  s_events++; return;
            default:  s_dropped++; continue;
            }
        }
        if (c == 0x1b) { s_esc = 1; continue; }
        if (c == '\n' && s_cr) { s_cr = false; continue; }   /* CR LF is one key */
        s_cr = false;
        if (c >= 0x20 && c <= 0x7e) {
            out->key = HB_KEY_CHAR;
            out->ch = (char)c;
            s_events++;
            return;
        }
        if (c == '\b' || c == 0x7f || c == '\t' || c == '\r' || c == '\n') {
            out->key = HB_KEY_CHAR;
            /* The keyboard sends enter as '\n', so CR is mapped to the same character rather than to itself: a page
             * that compared against '\n' would miss a terminal's enter. */
            out->ch = (c == 0x7f) ? '\b' : (c == '\r') ? '\n' : (char)c;
            if (c == '\r') s_cr = true;
            s_events++;
            return;
        }
        s_dropped++;
    }
}
