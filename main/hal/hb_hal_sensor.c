#include "hb_hal.h"
#include <stdio.h>
#include <string.h>
#include "driver/i2c.h"
#include "hb_board_pins.h"
#include "hb_log.h"
#include "freertos/FreeRTOS.h"

#define SHT3X_ADDR 0x44
#define MAX_SENSORS 8

typedef struct { char id[HB_ID_LEN]; char label[20]; char unit[6]; uint8_t addr; bool sht3x; } sensor_t;
static sensor_t s_sensors[MAX_SENSORS];
static size_t s_count;

static uint8_t crc8(const uint8_t *d, size_t n)
{
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

static void build_list(void)
{
    s_count = 0;
    hb_module_t m[12];
    size_t n = hb_hal_modules(m, 12);
    for (size_t i = 0; i < n && s_count < MAX_SENSORS; i++) {
        if (strcmp(m[i].id, "env2") == 0) {
            snprintf(s_sensors[s_count].id, HB_ID_LEN, "sht3x");
            snprintf(s_sensors[s_count].label, sizeof(s_sensors[s_count].label), "Temperature");
            snprintf(s_sensors[s_count].unit, sizeof(s_sensors[s_count].unit), "C");
            s_sensors[s_count].addr = SHT3X_ADDR;
            s_sensors[s_count].sht3x = true;
            s_count++;
            snprintf(s_sensors[s_count].id, HB_ID_LEN, "sht3x-h");
            snprintf(s_sensors[s_count].label, sizeof(s_sensors[s_count].label), "Humidity");
            snprintf(s_sensors[s_count].unit, sizeof(s_sensors[s_count].unit), "%%");
            s_sensors[s_count].addr = SHT3X_ADDR;
            s_sensors[s_count].sht3x = true;
            s_count++;
        } else if (strcmp(m[i].id, "env") == 0) {
            snprintf(s_sensors[s_count].id, HB_ID_LEN, "bme280");
            snprintf(s_sensors[s_count].label, sizeof(s_sensors[s_count].label), "BME280");
            snprintf(s_sensors[s_count].unit, sizeof(s_sensors[s_count].unit), "-");
            s_sensors[s_count].addr = m[i].addr;
            s_sensors[s_count].sht3x = false;
            s_count++;
        }
    }
}

size_t hb_hal_sensor_count(void) { build_list(); return s_count; }

hb_result_t hb_hal_sensor_read(size_t idx, char *label, size_t ln, float *value,
                               char *unit, size_t un)
{
    build_list();
    if (idx >= s_count) return HB_ERR_ARG;
    sensor_t *s = &s_sensors[idx];
    if (label) snprintf(label, ln, "%s", s->label);
    if (unit) snprintf(unit, un, "%s", s->unit);
    if (!s->sht3x) {
        // Detected but no calibrated driver in this build; say so instead of
        // reporting a plausible number.
        return HB_ERR_NO_HW;
    }
    uint8_t cmd[2] = { 0x24, 0x00 };   // single shot, high repeatability
    if (i2c_master_write_to_device(HB_I2C_PORT, s->addr, cmd, 2, pdMS_TO_TICKS(50)) != ESP_OK)
        return HB_ERR;
    vTaskDelay(pdMS_TO_TICKS(20));
    uint8_t buf[6];
    if (i2c_master_read_from_device(HB_I2C_PORT, s->addr, buf, 6, pdMS_TO_TICKS(50)) != ESP_OK)
        return HB_ERR;
    if (crc8(buf, 2) != buf[2] || crc8(buf + 3, 2) != buf[5]) return HB_ERR;
    uint16_t raw_t = (uint16_t)((buf[0] << 8) | buf[1]);
    uint16_t raw_h = (uint16_t)((buf[3] << 8) | buf[4]);
    if (strcmp(s->id, "sht3x-h") == 0) *value = 100.0f * (float)raw_h / 65535.0f;
    else *value = -45.0f + 175.0f * (float)raw_t / 65535.0f;
    return HB_OK;
}
