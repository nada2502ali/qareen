/* One place that turns a board profile into pin claims.
 *
 * The device build and the host harness used to claim pins from two different
 * lists: the profile on the device, and a hand-written set of ten numbers in
 * hb_hal_host.c on the host. They disagreed, so the GPIO page rendered on the
 * host showed 5, 6 and 7 held and 8, 9 free while the device showed the reverse,
 * and a host frame proved nothing about the board (Q82).
 *
 * Both backends now call this. A profile is generated from its manifest
 * (tools/boardgen.py), so the numbers here are the manifest's numbers, and the
 * host test compares the claimed set against the profile field by field. */
#include "hb_board_profile.h"
#include "hb_hal.h"

static void claim(const char *label, int pin)
{
    if (pin >= 0) (void)hb_hal_pin_claim(pin, label);
}

void hb_board_claim_pins(const hb_board_profile_t *bp)
{
    if (!bp) return;
    claim("panel cs", bp->cs);
    claim("panel dc", bp->dc);
    claim("panel sclk", bp->sclk);
    claim("panel mosi", bp->mosi);
    claim("panel rst", bp->rst);
    claim("panel bl", bp->bl);
    for (int i = 0; i < HB_PANEL_DATA_PINS; i++) claim("panel data", bp->data[i]);
    claim("panel wr", bp->wr);
    claim("panel rd", bp->rd);
    claim("in a", bp->in_a);
    claim("in b", bp->in_b);
    claim("in key", bp->in_key);
    /* The board's own user key. It was declared in the profile and claimed by nothing, so the
     * pin table counted GPIO6 as free and the GPIO app could offer it - a pin the board uses
     * for input, drawn as available (Q639, closed). Every pin the manifest names is claimed here or
     * the table does not know the board. */
    claim("user key", bp->user_key);
    claim("radio cs", bp->radio_cs);
    claim("radio irq", bp->radio_irq);
    claim("radio busy", bp->radio_busy);
    claim("radio rst", bp->radio_rst);
    claim("radio dio1", bp->radio_dio1);
    claim("radio sw0", bp->radio_sw0);
    claim("radio sw1", bp->radio_sw1);
    claim("i2c sda", bp->i2c_sda);
    claim("i2c scl", bp->i2c_scl);
    claim("sd cs", bp->sd_cs);
    claim("sd mosi", bp->sd_mosi);
    claim("sd miso", bp->sd_miso);
    claim("sd sclk", bp->sd_sclk);
    claim("pwr en", bp->pwr_en);
    claim("batt adc", bp->batt_adc);
    for (int i = 0; i < 3; i++) claim("kb sel", bp->kb_sel[i]);
    for (int i = 0; i < HB_KB_IN_MAX; i++) claim("kb in", bp->kb_in[i]);
}
