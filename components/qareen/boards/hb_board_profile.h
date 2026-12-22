#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "hb_types.h"

// Board profiles. The firmware is one binary per board profile: the profile
// carries the panel bus, the pin map and the peripherals the board claims.
// ESP32-S3 has no board ID EEPROM, so the profile is chosen at build time and
// confirmed by probing the devices it claims at boot. A claim that does not
// answer drops the board to the safe profile instead of pretending.

#define HB_PANEL_DATA_PINS 8
#define HB_KB_IN_MAX 8

typedef enum {
    HB_PANEL_NONE = 0,
    HB_PANEL_ST7789_SPI,
    HB_PANEL_ST7789_I80,
} hb_panel_bus_t;

// Size classes drive layout, not just pixels: the UI must be able to ask for a
// class and lay itself out, instead of assuming a small handheld panel anywhere.
typedef enum {
    HB_SIZE_SMALL = 0,   // up to 320x240 handheld
    HB_SIZE_MEDIUM,      // 480x320 and similar
    HB_SIZE_LARGE,       // 800x480
    HB_SIZE_XL,          // 1024x600 and above
} hb_size_class_t;

/* A feature asks for a role, never for a number.
 *
 * The GPIO app used to offer the literal pins {4,5,6,7} on every board; those are
 * the keyboard matrix on a Cardputer and the panel's reset, chip select and
 * data/command lines on a T-Display S3, and the app drove them as if the header
 * were empty (N1). With roles there is no int to hardcode: a board says which pin
 * a role is, or -1 when it has no such thing, and the app can only ask for a role.
 * These four are the claimable slots: pins the board exposes and does not use
 * itself. A board with none answers -1 for all four, and the app says so. */
typedef enum {
    HB_ROLE_GPIO_A = 0,
    HB_ROLE_GPIO_B,
    HB_ROLE_GPIO_C,
    HB_ROLE_GPIO_D,
    HB_ROLE__COUNT
} hb_pin_role_t;

const char *hb_role_name(hb_pin_role_t r);

hb_size_class_t hb_size_class_for(uint16_t w, uint16_t h);
const char *hb_size_class_name(hb_size_class_t c);

typedef enum {
    HB_INPUT_NONE = 0,
    HB_INPUT_ENCODER,
    HB_INPUT_KEYBOARD_I2C,
    HB_INPUT_KEYBOARD_MATRIX,
    HB_INPUT_TRACKBALL,
    HB_INPUT_SERIAL,   /* no key reader on the board: the control surface is the native USB CDC port */
} hb_input_kind_t;

typedef enum {
    HB_DEV_NONE      = 0,
    HB_DEV_CC1101    = 1u << 0,
    HB_DEV_SX1262    = 1u << 1,
    HB_DEV_PN532     = 1u << 2,
    HB_DEV_IR        = 1u << 3,
    HB_DEV_KEYBOARD  = 1u << 4,
    HB_DEV_TRACKBALL = 1u << 5,
    HB_DEV_ENCODER   = 1u << 6,
    HB_DEV_SD        = 1u << 7,
    HB_DEV_BATTERY   = 1u << 8,
    /* A battery the board measures with a fuel gauge rather than a divider. Its own flag, because the two are
     * different claims: HB_DEV_BATTERY says the board has a battery, this says what answers for it. */
    HB_DEV_FUEL_GAUGE = 1u << 9,
} hb_dev_t;

/* Q451 closed: the devices the boot actually probes, and therefore the only claim that can FAIL. IR is not in it: two
 * manifests claim HB_DEV_IR and nothing can probe it (the HAL answers a constant), so the boot SKIPs a device the
 * manifest says is there rather than failing a board for a part it cannot read. The claim itself stays - the part
 * is really on those boards - and the gap is Q452, registered by the audit. */
#define HB_DEV_PROBE_MASK (HB_DEV_CC1101 | HB_DEV_SX1262 | HB_DEV_PN532)

/* Which chip the radio's chip select belongs to, from the board's own claim.
 *
 * A manifest carries one radio_cs, and on the T-Deck that pin is the SX1262's chip select. The CC1101 probe reads a
 * VERSION register at radio_cs and accepts 0x04-0x24, so on that board it measured "a plausible byte came back" from
 * a different chip: whatever the SX1262 answers to an opcode it does not know. Nothing was exploitable - the T-Deck
 * never confirmed for the reason item 5 is about, so the false CC1101 never reached a page - but the day the SX1262
 * probe lands, the same read would have given the T-Deck a sub-GHz radio it does not have, and the terminal's
 * sub-GHz commands ask this question through hb_hal_subghz_present(), which looks for the module the CC1101 probe
 * registers. So the probe asks the claim first: a board that names an SX1262 has no CC1101 at that pin.
 *
 * Both bits is a manifest this function cannot resolve - one chip select, two chips - and it answers no rather than
 * picking one. */
static inline bool hb_radio_is_cc1101(uint32_t devices)
{
    return (devices & HB_DEV_CC1101) != 0 && (devices & HB_DEV_SX1262) == 0;
}

typedef struct {
    const char *id;
    const char *name;
    const char *doc;

    hb_panel_bus_t panel_bus;
    uint16_t width, height;
    bool swap_xy, mirror_x, mirror_y, invert, no_reset;
    int16_t cs, dc, sclk, mosi, rst, bl;
    int16_t data[HB_PANEL_DATA_PINS];
    int16_t wr, rd;

    hb_size_class_t size_class;
    hb_input_kind_t input;
    int16_t in_a, in_b, in_key;
    /* Q555 closed: a user button the board carries beside the encoder, -1 where it has none. Declared so the firmware can
     * read it; nothing binds it to an action yet. LilyGO's pin map for the T-Embed CC1101 puts it on GPIO6
     * (the vendor's pin map, V1.0, cited there to schematic page 2 and the factory test), and Bruce's board header agrees
     * (BK_BTN 6, DEEPSLEEP_WAKEUP_PIN 6). Neither the pin map nor the schematic page is in this repo: the number
     * comes from material read outside the tree and not kept, so this comment records where it came from and is not
     * evidence anyone can open. A pin map describes the reference design, so whether the button is populated on a
     * given unit is still a question for the board in hand. */
    int16_t user_key;

    uint32_t devices;
    int16_t radio_cs, radio_irq, radio_busy, radio_rst, radio_dio1, radio_sw0, radio_sw1;
    int16_t i2c_sda, i2c_scl, sd_cs, sd_mosi, sd_miso, sd_sclk, pwr_en, batt_adc;
    /* Q775: how the card is wired. An SPI card needs a chip select and the three bus lines; an SDMMC card has a command
     * line, a clock and its data lines and no chip select at all. The board says which; the firmware still implements
     * only SPI, so a board that declares sdmmc reports SD as unavailable rather than present and broken. */
    const char *sd_transport;
    int16_t sd_cmd, sd_clk, sd_d0;
    /* Q775: the infrared pair the pin map names - a transmit line and a receive line, -1 on a board with neither. */
    int16_t ir_tx, ir_rx;

    // A keyboard, where the board has one. Two shapes, because the boards use two:
    // a 74HC138 matrix (three select lines into the decoder, the decoder's outputs
    // read back on the other pins) and an I2C keyboard MCU (an address and an
    // interrupt line). Zero means not fitted, and a board that has none says so
    // rather than reporting a surface that never fires.
    int16_t kb_sel[3];
    int16_t kb_in[HB_KB_IN_MAX];
    uint8_t kb_sel_n, kb_in_n;
    uint8_t kb_i2c_addr;
    int16_t kb_int;
    const char *keys_doc;
} hb_board_profile_t;

/* Claim every pin the profile names, so a feature that asks for one is refused
 * with the holder's name instead of silently taking it from the keyboard, the
 * panel or the ADC. One implementation for the device and the host: two lists
 * drifted and the host frame stopped describing the board (Q82). */
void hb_board_claim_pins(const hb_board_profile_t *bp);

/* ESP32-S3 ADC1 channel for a GPIO, or -1 when that pin is not an ADC1 input.
 * ADC1 channels 0..9 are GPIO1..GPIO10 on this chip. The battery driver used to
 * read ADC_CHANNEL_2 whatever the profile said, so on a board whose divider sits
 * on another pin the table named the right pin and the reading came from the wrong
 * one (Q83). Pure arithmetic, so the host test can check it for every profile. */
static inline int hb_adc1_channel_for_pin(int pin)
{
    return (pin >= 1 && pin <= 10) ? pin - 1 : -1;
}

void hb_profile_init(void);
/* Choose the profile this run is drawing, by manifest id. The harness is the caller: it renders a board it was
 * told to draw, so the board is the one HB_BOARD names rather than the one this binary was built for. */
void hb_profile_select(const char *id);
const hb_board_profile_t *hb_profile_active(void);
const hb_board_profile_t *hb_profile_by_id(const char *id);
const hb_board_profile_t *hb_profile_built(void);
bool hb_profile_confirmed(void);
uint32_t hb_profile_missing(void);
void hb_profile_report_found(uint32_t found);
size_t hb_profile_all(const hb_board_profile_t **out, size_t max);
const char *hb_profile_dev_name(uint32_t dev);
