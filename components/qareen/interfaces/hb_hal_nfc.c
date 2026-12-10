#include "hb_hal.h"
#include "hb_board_pins.h"
#include "hb_pn532.h"
#include <string.h>
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "../src/core/hb_log.h"

#define PN532_ADDR 0x24

static bool module_present(const char *id)
{
    hb_module_t m[12];
    size_t n = hb_hal_modules(m, 12);
    for (size_t i = 0; i < n; i++)
        if (strcmp(m[i].id, id) == 0) return true;
    return false;
}

bool hb_hal_nfc_present(void) { return module_present("nfc"); }

/* --- the bus the reader sits on -------------------------------------------
 * One write of one frame, one read of one frame, in the PN532's I2C shape: a status byte in
 * front of the data, and the frame read in two pieces because the reader sends the length before
 * the body and a read of more bytes than the reader holds ends in a bus timeout rather than a
 * short transfer. */
static int pn532_i2c_write(void *ctx, const uint8_t *b, size_t n)
{
    (void)ctx;
    i2c_cmd_handle_t c = i2c_cmd_link_create();
    i2c_master_start(c);
    i2c_master_write_byte(c, (PN532_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(c, b, n, true);
    i2c_master_stop(c);
    const esp_err_t e = i2c_master_cmd_begin(HB_I2C_PORT, c, pdMS_TO_TICKS(50));
    i2c_cmd_link_delete(c);
    return e == ESP_OK ? 0 : -1;
}

static int pn532_i2c_take(uint8_t *b, size_t n)
{
    i2c_cmd_handle_t c = i2c_cmd_link_create();
    i2c_master_start(c);
    i2c_master_write_byte(c, (PN532_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read(c, b, n, I2C_MASTER_LAST_NACK);
    i2c_master_stop(c);
    const esp_err_t e = i2c_master_cmd_begin(HB_I2C_PORT, c, pdMS_TO_TICKS(50));
    i2c_cmd_link_delete(c);
    return e == ESP_OK ? 0 : -1;
}

static int pn532_i2c_read(void *ctx, uint8_t *b, size_t n, size_t *got, int timeout_ms)
{
    (void)ctx;
    *got = 0;
    /* The reader is asked, not waited on blindly: a status byte of 0x01 says a frame is ready and
     * anything else says to come back. The window is the caller's, because how long a passive
     * target takes to answer is a property of the field and not of this function. */
    for (int waited = 0; waited <= timeout_ms; waited += 5) {
        uint8_t st = 0;
        if (pn532_i2c_take(&st, 1) != 0) return -1;
        if (st == 0x01) break;
        if (waited >= timeout_ms) return 0;
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    uint8_t hdr[5];
    if (pn532_i2c_take(hdr, sizeof hdr) != 0) return -1;
    if (hdr[0] != 0x00 || hdr[1] != 0x00 || hdr[2] != 0xFF) return -1;
    const size_t len = hdr[3];
    memcpy(b, hdr, sizeof hdr);
    if (len == 0) {
        /* The acknowledgement is six bytes: the five above and one more. */
        if (n < 6) return -1;
        if (pn532_i2c_take(b + 5, 1) != 0) return -1;
        *got = 6;
        return 0;
    }
    if (n < len + 7) return -1;
    if (pn532_i2c_take(b + 5, len + 2) != 0) return -1;
    *got = len + 7;
    return 0;
}

hb_result_t hb_hal_nfc_poll(char *uid_hex, size_t n)
{
    if (uid_hex && n) uid_hex[0] = 0;
    if (!hb_hal_nfc_present()) return HB_ERR_NO_HW;
    hb_pn532_bus_t bus = { pn532_i2c_write, pn532_i2c_read, NULL };
    uint8_t uid[HB_PN532_UID_MAX];
    size_t len = 0;
    /* 250 ms: a type A tag answers a poll in a few tens of milliseconds and a field with nothing
     * in it never answers at all, so the window has to be long enough for the slow case and short
     * enough that a press does not look like a hang. */
    const hb_pn532_outcome_t o = hb_pn532_read_uid(&bus, uid, sizeof uid, &len, 250);
    if (o == HB_PN532_TAG) {
        if (hb_pn532_uid_hex(uid, len, uid_hex, n) == 0) return HB_ERR_ARG;
        return HB_OK;
    }
    /* Each of these is a different sentence on the page: an empty field, a reader that was found
     * and did not answer, and a frame that was not the answer to the command that went out. */
    HB_LOGW("nfc", "poll: %s", hb_pn532_outcome_name(o));
    if (o == HB_PN532_NO_TAG) return HB_ERR_NO_TAG;
    if (o == HB_PN532_BAD_ANSWER || o == HB_PN532_BAD_FRAME) return HB_ERR_READER;
    if (o == HB_PN532_IO) return HB_ERR_READER;
    return HB_ERR_READER;
}
