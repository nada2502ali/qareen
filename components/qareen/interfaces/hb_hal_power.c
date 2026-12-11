#include "hb_hal.h"
#include "hb_board_pins.h"
#include "hb_board_profile.h"
#include "../src/core/hb_gauge.h"
#include "../src/core/hb_log.h"
#ifndef HB_SIM_NO_ADC
#include "driver/i2c.h"
#endif
#ifndef HB_SIM_NO_ADC
#include "esp_adc/adc_oneshot.h"
#include "driver/temperature_sensor.h"
static adc_oneshot_unit_handle_t s_adc;
static adc_channel_t s_chan;
static temperature_sensor_handle_t s_ts;
#endif

// HB_SIM_NO_ADC is set only for the emulator build. ESP-IDF's esp_adc component
// runs a SAR self-calibration from a constructor before app_main, and QEMU's
// esp32s3 machine does not model the SAR done bit, so the boot spins there
// forever. With the flag, battery and die temperature report "no hardware",
// which is what the emulator is. The shipped build never defines it.

/* The BQ27220 fuel gauge, read only: standard command 0x2C for StateOfCharge and 0x08 for Voltage. Nothing is
 * written to the part, and the charger at 0x6B is not touched - a gauge is a measurement, and a charger is a
 * control this tree has no business driving to draw a number on a strip. Two registers are read rather than one so
 * that a device that is not a BQ27220 (the T-Deck's keyboard controller also answers at 0x55) fails the voltage
 * range instead of returning a plausible-looking percentage. */
#define BQ27220_ADDR 0x55
#define BQ27220_SOC  0x2C
#define BQ27220_VOLT 0x08

#ifdef HB_SIM_NO_ADC
static hb_result_t gauge_read(int *pct)
{
    (void)pct;
    return HB_ERR_NO_HW;   /* the emulator has no I2C bus: it is not a board with a gauge on it */
}
#else
static hb_result_t gauge_word(uint8_t cmd, uint8_t b[2])
{
    if (i2c_master_write_to_device(HB_I2C_PORT, BQ27220_ADDR, &cmd, 1, pdMS_TO_TICKS(50)) != ESP_OK)
        return HB_ERR_NO_HW;
    if (i2c_master_read_from_device(HB_I2C_PORT, BQ27220_ADDR, b, 2, pdMS_TO_TICKS(50)) != ESP_OK)
        return HB_ERR_NO_HW;
    return HB_OK;
}

static hb_result_t gauge_read(int *pct)
{
    uint8_t soc[2], mv[2];
    if (gauge_word(BQ27220_SOC, soc) != HB_OK) return HB_ERR_NO_HW;
    if (gauge_word(BQ27220_VOLT, mv) != HB_OK) return HB_ERR_NO_HW;
    const int v = hb_gauge_decode_mv(mv);
    if (!hb_gauge_mv_ok(v)) return HB_ERR_NO_HW;          /* not a gauge, or a gauge that cannot see a battery */
    const int s = hb_gauge_decode_soc(soc);
    if (!hb_gauge_soc_ok(s)) return HB_ERR_NO_HW;         /* a number outside 0..100 is not a charge */
    *pct = s;
    return HB_OK;
}
#endif

hb_result_t hb_hal_power_battery(int *pct, bool *charging)
{
    if (!pct || !charging) return HB_ERR_ARG;
    *charging = false;
#ifdef HB_SIM_NO_ADC
    return HB_ERR_NO_HW;
#else
    /* The profile says which part answers for the battery. A board that declares a gauge is read from the gauge;
     * a board with a divider is read from the divider; a board with neither reports no hardware, and the strip
     * keeps its empty shell and "--" rather than a number nothing measured. */
    const hb_board_profile_t *bp0 = hb_profile_active();
    if (bp0 && (bp0->devices & HB_DEV_FUEL_GAUGE)) return gauge_read(pct);
    if (!s_adc) {
        /* The channel comes from the board, not from this file. A profile with no
         * battery divider (-1) reports no hardware instead of reading an unrelated
         * pin, and a divider on a pin that is not an ADC1 input is a profile error
         * the reading must not paper over. */
        const hb_board_profile_t *bp = hb_profile_active();
        const int ch = bp ? hb_adc1_channel_for_pin(bp->batt_adc) : -1;
        if (ch < 0) return HB_ERR_NO_HW;
        s_chan = (adc_channel_t)ch;
        adc_oneshot_unit_init_cfg_t u = { .unit_id = ADC_UNIT_1 };
        if (adc_oneshot_new_unit(&u, &s_adc) != ESP_OK) return HB_ERR_NO_HW;
        adc_oneshot_chan_cfg_t c = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12 };
        if (adc_oneshot_config_channel(s_adc, s_chan, &c) != ESP_OK) return HB_ERR_NO_HW;
    }
    int raw = 0;
    if (adc_oneshot_read(s_adc, s_chan, &raw) != ESP_OK) return HB_ERR_NO_HW;
    // 12-bit raw on a 1:2 divider: 0..4095 -> 0..8.4 V, 3.0 V empty / 4.2 V full
    float v = (float)raw * 8.4f / 4095.0f;
    int p = (int)((v - 3.0f) * 100.0f / 1.2f);
    if (p < 0) p = 0;
    if (p > 100) p = 100;
    *pct = p;
    return HB_OK;
#endif
}

hb_result_t hb_hal_power_temp(float *c)
{
    if (!c) return HB_ERR_ARG;
#ifdef HB_SIM_NO_ADC
    return HB_ERR_NO_HW;
#else
    if (!s_ts) {
        temperature_sensor_config_t cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
        if (temperature_sensor_install(&cfg, &s_ts) != ESP_OK) return HB_ERR_NO_HW;
        temperature_sensor_enable(s_ts);
    }
    if (temperature_sensor_get_celsius(s_ts, c) != ESP_OK) return HB_ERR;
    return HB_OK;
#endif
}
