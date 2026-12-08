#include "hb_hal.h"
#include "hb_board_pins.h"
#include "hb_board_profile.h"
#include "../src/core/hb_log.h"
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

hb_result_t hb_hal_power_battery(int *pct, bool *charging)
{
    if (!pct || !charging) return HB_ERR_ARG;
    *charging = false;
#ifdef HB_SIM_NO_ADC
    return HB_ERR_NO_HW;
#else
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
