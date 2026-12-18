#include "hb_hal.h"
#include "hb_board_profile.h"
#include "hb_board_pins.h"
#include <string.h>
#include <stdio.h>
#include "driver/i2c.h"
#include "driver/spi_master.h"
#include "esp_mac.h"
#include "esp_psram.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "../src/core/hb_log.h"

static hb_board_t s_board;
static hb_module_t s_mods[12];
static size_t s_nmods;
static bool s_i2c_ok, s_spi_ok;
/* The radio's SPI device. One handle for whichever part the board's radio_cs belongs to: the probe adds it
 * once and both readers use it. It was named for one part, which read as a fact about the chip and was only a pin. */
static spi_device_handle_t s_radio;

static bool i2c_probe(uint8_t addr)
{
    if (!s_i2c_ok) return false;
    i2c_cmd_handle_t c = i2c_cmd_link_create();
    i2c_master_start(c);
    i2c_master_write_byte(c, (addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_stop(c);
    esp_err_t e = i2c_master_cmd_begin(HB_I2C_PORT, c, pdMS_TO_TICKS(40));
    i2c_cmd_link_delete(c);
    return e == ESP_OK;
}

static void add_mod(const char *id, const char *label, const char *detail, hb_bus_t bus, uint8_t addr)
{
    if (s_nmods >= sizeof(s_mods) / sizeof(s_mods[0])) return;
    hb_module_t *m = &s_mods[s_nmods++];
    snprintf(m->id, sizeof(m->id), "%s", id);
    snprintf(m->label, sizeof(m->label), "%s", label);
    snprintf(m->detail, sizeof(m->detail), "%s", detail);
    m->bus = bus;
    m->addr = addr;
    m->present = true;
    HB_LOGI("board", "module %s at %s 0x%02x", id, bus == HB_BUS_I2C ? "i2c" : "spi", addr);
}

static uint8_t cc1101_read_reg(uint8_t reg)
{
    if (!s_radio) return 0;
    uint8_t tx[2] = { (uint8_t)(0x80 | reg), 0x00 };
    uint8_t rx[2] = { 0, 0 };
    spi_transaction_t t = { .length = 16 * 8 / 8, .tx_buffer = tx, .rx_buffer = rx };
    t.length = 16;
    if (spi_device_transmit(s_radio, &t) != ESP_OK) return 0;
    return rx[1];
}

/* The SX1262's answer, one opcode: GetStatus (0xC0) returns one byte whose low nibble is the chip mode.
 *
 * The T-Deck is the one board that claims this part and nothing in the tree could ask it anything, so the board could
 * not confirm itself: it claims an SX1262, HB_DEV_PROBE_MASK says an SX1262 is a claim the boot must answer for, and
 * no probe ever set the bit. The board fell to the safe profile on every boot and drew nothing.
 *
 * The pass band is the honest weak point and it is stated rather than hidden: STBY_RC(2) through TX(6) are the modes
 * this part reports when it is answering, and 0x0 / 0xF are a MISO line stuck low or high. A part that answers with
 * something else is not an SX1262, but which of 2..6 a real T-Deck reports at boot is unmeasured - there is no board
 * here - so a T-Deck that fails this probe is a question for the board, not a proof that the part is absent. */
static uint8_t sx1262_get_status(uint8_t *out)
{
    if (!s_radio || !out) return 0;
    uint8_t tx[2] = { 0xC0, 0x00 };
    uint8_t rx[2] = { 0, 0 };
    spi_transaction_t t = { .length = 16, .tx_buffer = tx, .rx_buffer = rx };
    if (spi_device_transmit(s_radio, &t) != ESP_OK) return 0;
    *out = rx[1];
    return 1;
}


static char s_unit_id[20];

const char *hb_hal_unit_id(void) { return s_unit_id[0] ? s_unit_id : "QR-UNASSIGNED"; }

/* Twelve hex characters from all six MAC bytes. The three-byte device_id above is an access-point suffix
 * and is deliberately left alone; an identity a record carries has to be as wide as the part gives us. */
static void unit_id_from_mac(const uint8_t mac[6])
{
    bool all0 = true, allf = true;
    for (int i = 0; i < 6; i++) {
        if (mac[i] != 0x00) all0 = false;
        if (mac[i] != 0xFF) allf = false;
    }
    if (all0 || allf) {
        snprintf(s_unit_id, sizeof s_unit_id, "QR-UNASSIGNED");
        return;
    }
    snprintf(s_unit_id, sizeof s_unit_id, "QR-%02X%02X%02X%02X%02X%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

void hb_hal_init(void)
{
    memset(&s_board, 0, sizeof(s_board));
    memset(s_mods, 0, sizeof(s_mods));
    s_nmods = 0;

    hb_profile_init();
    const hb_board_profile_t *bp = hb_profile_active();
    hb_hal_pin_reset();
    hb_board_claim_pins(bp);

    uint8_t mac[6] = { 0 };
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    unit_id_from_mac(mac);
    snprintf(s_board.device_id, sizeof(s_board.device_id), "QR-%02X%02X%02X", mac[3], mac[4], mac[5]);
    snprintf(s_board.name, sizeof(s_board.name), "%s", bp->name);
    snprintf(s_board.profile, sizeof(s_board.profile), "%s", bp->id);

    // Every bus below comes from the active profile. A profile that does not
    // carry a bus leaves it closed instead of probing pins that belong to
    // something else on that board.
    if (bp->i2c_sda >= 0 && bp->i2c_scl >= 0) {
        i2c_config_t cfg = {
            .mode = I2C_MODE_MASTER,
            .sda_io_num = bp->i2c_sda, .sda_pullup_en = GPIO_PULLUP_ENABLE,
            .scl_io_num = bp->i2c_scl, .scl_pullup_en = GPIO_PULLUP_ENABLE,
            .master.clk_speed = 100000,
        };
        s_i2c_ok = (i2c_param_config(HB_I2C_PORT, &cfg) == ESP_OK &&
                    i2c_driver_install(HB_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0) == ESP_OK);
    }

    if (bp->sclk >= 0 && bp->mosi >= 0) {
        /* One owner for SPI2, and it sizes the bus for the largest transfer that
         * will cross it: the panel's partial flush is width * 80 * 2 bytes, far
         * more than a radio frame. The panel used to initialise the same host a
         * second time with its own limit and tolerate the "already installed"
         * error, so whichever ran first decided the limit - and if the board ran
         * first, every flush over 4 KB was rejected on a bus that looked fine. */
        uint32_t xfer = 4096;
        if (bp->width > 0 && (uint32_t)bp->width * 80u * 2u > xfer) xfer = (uint32_t)bp->width * 80u * 2u;
        spi_bus_config_t bus = {
            .mosi_io_num = bp->mosi,
            .miso_io_num = bp->sd_miso >= 0 ? bp->sd_miso : -1,
            .sclk_io_num = bp->sclk,
            .quadwp_io_num = -1, .quadhd_io_num = -1,
            .max_transfer_sz = (int)xfer,
        };
        s_spi_ok = (spi_bus_initialize(HB_SPI_HOST, &bus, SPI_DMA_CH_AUTO) == ESP_OK);
    }

    hb_hal_rescan();
}

hb_result_t hb_hal_rescan(void)
{
    const hb_board_profile_t *bp = hb_profile_active();
    uint32_t found = 0;
    s_nmods = 0;

    bool pn532 = s_i2c_ok && i2c_probe(0x24);
    bool bme = s_i2c_ok && (i2c_probe(0x76) || i2c_probe(0x77));
    bool sht = s_i2c_ok && i2c_probe(0x44);

    if (pn532) { add_mod("nfc", "PN532 NFC", "ISO14443A reader", HB_BUS_I2C, 0x24); found |= HB_DEV_PN532; }
    if (bme) add_mod("env", "BME280", "temp / humidity / pressure", HB_BUS_I2C, 0x76);
    if (sht) add_mod("env2", "SHT3x", "temp / humidity", HB_BUS_I2C, 0x44);

    /* One chip select, one part: the manifest's radio_cs is whichever radio the board declares, and hb_radio_is_cc1101
     * answers which probe may read there. Two probes on one pin is how the T-Deck came to measure an SX1262 and call
     * the answer a CC1101 (item 6). */
    if (s_spi_ok && bp->radio_cs >= 0) {
        if (!s_radio) {
            spi_device_interface_config_t dev = {
                .clock_speed_hz = 1000000, .mode = 0, .spics_io_num = bp->radio_cs, .queue_size = 1,
            };
            spi_bus_add_device(HB_SPI_HOST, &dev, &s_radio);
        }
        if (hb_radio_is_cc1101(bp->devices)) {
            uint8_t ver = cc1101_read_reg(0x31);   // VERSION
            if (ver >= 0x04 && ver <= 0x24) {
                char d[40];
                snprintf(d, sizeof(d), "CC1101 rev 0x%02x", ver);
                add_mod("rf", "CC1101 Sub-GHz", d, HB_BUS_SPI, 0);
                found |= HB_DEV_CC1101;
            }
        } else if ((bp->devices & HB_DEV_SX1262) != 0) {
            uint8_t st = 0;
            if (sx1262_get_status(&st) && (st & 0x0F) >= 0x02 && (st & 0x0F) <= 0x06) {
                char d[40];
                snprintf(d, sizeof(d), "status 0x%02x, no driver", st);
                /* Its own module id: hb_hal_subghz_present() looks for "rf" and speaks about the CC1101, and a part
                 * that answered is not a receive path. The module list is what answered on the bus. */
                add_mod("rf1262", "SX1262 LoRa", d, HB_BUS_SPI, 0);
                found |= HB_DEV_SX1262;
            }
        }
    }

    // The profile decides what this board claims. The probe decides whether we
    // are allowed to believe it.
    hb_profile_report_found(found);

    s_board.known = hb_profile_confirmed();
    if (!s_board.known) {
        const hb_board_profile_t *safe = hb_profile_active();
        snprintf(s_board.profile, sizeof(s_board.profile), "%s", safe->id);
        snprintf(s_board.name, sizeof(s_board.name), "%s", safe->name);
    }
    HB_LOGI("board", "%s profile=%s modules=%u confirmed=%d missing=0x%x",
            s_board.device_id, s_board.profile, (unsigned)s_nmods,
            (int)s_board.known, (unsigned)hb_profile_missing());
    return HB_OK;
}

const hb_board_t *hb_hal_board(void) { return &s_board; }
bool hb_hal_is_host(void) { return false; }
size_t hb_hal_modules(hb_module_t *out, size_t max)
{
    size_t n = s_nmods < max ? s_nmods : max;
    if (out) memcpy(out, s_mods, n * sizeof(hb_module_t));
    return n;
}

// --- external RAM -----------------------------------------------------------
// esp_psram_is_initialized() is the driver's own answer, after the boot init in
// cpu_start has run or been skipped. With CONFIG_SPIRAM_IGNORE_NOTFOUND a
// missing die leaves this false and the rest of the system keeps booting.

bool hb_hal_board_psram_present(void) { return esp_psram_is_initialized(); }

uint32_t hb_hal_board_psram_total_kb(void)
{
    return (uint32_t)(heap_caps_get_total_size(MALLOC_CAP_SPIRAM) / 1024);
}
