#include "hb_hal.h"
#include <stdio.h>
#include <string.h>
#include "driver/i2c.h"
#include "hb_board_pins.h"
#include "../src/core/hb_log.h"
#include "freertos/FreeRTOS.h"

#define SHT3X_ADDR 0x44
#define MAX_SENSORS 8
#define HB_SENSOR_CHANNELS 3

/* A driver is a table entry, not a branch in the app. Each entry names the module
 * id the probe reports, the channels it can produce, and the function that reads
 * one channel. A module the probe finds with no entry here is reported as a
 * detected chip with no driver, which is a fact about this build; it is not
 * reported as "driver pending" by a screen that has no idea which chip it is
 * looking at. */

typedef hb_result_t (*sensor_read_fn)(uint8_t addr, uint8_t channel, float *out);

typedef struct {
    const char *module_id;      // what hb_hal_modules() calls it
    const char *chip;           // what the datasheet calls it
    sensor_read_fn read;
    uint8_t channels;
    const char *label[HB_SENSOR_CHANNELS];
    const char *unit[HB_SENSOR_CHANNELS];
} sensor_driver_t;

static uint8_t crc8(const uint8_t *d, size_t n)
{
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
    }
    return crc;
}

// SHT3x: single shot, high repeatability, then six bytes with two CRC8s.
static hb_result_t sht3x_read(uint8_t addr, uint8_t channel, float *out)
{
    uint8_t cmd[2] = { 0x24, 0x00 };
    if (i2c_master_write_to_device(HB_I2C_PORT, addr, cmd, 2, pdMS_TO_TICKS(50)) != ESP_OK)
        return HB_ERR;
    vTaskDelay(pdMS_TO_TICKS(20));
    uint8_t buf[6];
    if (i2c_master_read_from_device(HB_I2C_PORT, addr, buf, 6, pdMS_TO_TICKS(50)) != ESP_OK)
        return HB_ERR;
    if (crc8(buf, 2) != buf[2] || crc8(buf + 3, 2) != buf[5]) return HB_ERR;
    uint16_t raw_t = (uint16_t)((buf[0] << 8) | buf[1]);
    uint16_t raw_h = (uint16_t)((buf[3] << 8) | buf[4]);
    *out = (channel == 1) ? 100.0f * (float)raw_h / 65535.0f
                          : -45.0f + 175.0f * (float)raw_t / 65535.0f;
    return HB_OK;
}

static const sensor_driver_t s_drivers[] = {
    { "env2", "SHT3x", sht3x_read, 2, { "Temperature", "Humidity", NULL }, { "C", "%", NULL } },
};

typedef struct {
    char id[HB_ID_LEN];
    char label[20];
    char unit[6];
    char chip[16];
    uint8_t addr;
    uint8_t channel;
    const sensor_driver_t *driver;   // NULL: detected, no driver in this build
} sensor_t;

static sensor_t s_sensors[MAX_SENSORS];
static size_t s_count;

static const sensor_driver_t *driver_for(const char *module_id)
{
    for (size_t i = 0; i < sizeof(s_drivers) / sizeof(s_drivers[0]); i++)
        if (strcmp(s_drivers[i].module_id, module_id) == 0) return &s_drivers[i];
    return NULL;
}

static void build_list(void)
{
    s_count = 0;
    hb_module_t m[12];
    size_t n = hb_hal_modules(m, 12);
    for (size_t i = 0; i < n && s_count < MAX_SENSORS; i++) {
        const sensor_driver_t *d = driver_for(m[i].id);
        if (d) {
            for (uint8_t ch = 0; ch < d->channels && s_count < MAX_SENSORS; ch++) {
                sensor_t *s = &s_sensors[s_count++];
                memset(s, 0, sizeof *s);
                snprintf(s->id, HB_ID_LEN, "%.*s-%u", (int)(HB_ID_LEN - 6), d->chip, (unsigned)ch);
                snprintf(s->label, sizeof s->label, "%s", d->label[ch]);
                snprintf(s->unit, sizeof s->unit, "%s", d->unit[ch]);
                snprintf(s->chip, sizeof s->chip, "%s", d->chip);
                s->addr = m[i].addr;
                s->channel = ch;
                s->driver = d;
            }
        } else {
            // Detected on the bus, no driver entry: say which chip it is and that
            // this build cannot read it, rather than guessing at a reading.
            sensor_t *s = &s_sensors[s_count++];
            memset(s, 0, sizeof *s);
            snprintf(s->id, HB_ID_LEN, "%.*s", (int)(HB_ID_LEN - 1), m[i].id);
            snprintf(s->label, sizeof s->label, "%.*s", (int)(sizeof s->label - 1), m[i].id);
            snprintf(s->chip, sizeof s->chip, "%.*s", (int)(sizeof s->chip - 1), m[i].id);
            s->addr = m[i].addr;
            s->driver = NULL;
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
    // HB_ERR_NO_HW means "no driver for this chip", which the screen reports as
    // such. HB_ERR means the driver exists and the read failed.
    if (!s->driver || !value) return HB_ERR_NO_HW;
    return s->driver->read(s->addr, s->channel, value);
}

const char *hb_hal_sensor_chip(size_t idx)
{
    build_list();
    return idx < s_count ? s_sensors[idx].chip : "";
}

bool hb_hal_sensor_has_driver(size_t idx)
{
    build_list();
    return idx < s_count && s_sensors[idx].driver != NULL;
}
