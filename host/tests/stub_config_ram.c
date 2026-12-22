/* A RAM map for the two config calls the log writer makes.
 *
 * hb_log_init() reads the PERSIST switch and hb_log_set_persist() writes it back (Q577), so any suite that links
 * hb_log.c needs the config layer. The suites that link stub_hal.c get it from there, but stub_hal.c also defines
 * the time source and the storage HAL, and a suite that links the real hb_time.c and the real hb_hal_host.c -
 * test_clock is one - cannot take it: the two definitions collide. hb_config.c itself is NVS-backed and would drag
 * nvs_flash_init() and the nvs_* API into a suite that has no flash.
 *
 * So this file holds two keys in memory and nothing else. It is deliberately small: a symbol a suite needs and this
 * file does not define is a link error that names it, which is the loud failure this stub is supposed to give. If a
 * third suite wants it, that is the moment to move these into a file that is split off stub_hal.c properly.
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "hb_config.h"

#define CFG_RAM_SLOTS 4

static struct { char k[32]; int32_t v; bool used; } s_cfg[CFG_RAM_SLOTS];

bool hb_config_ready(void) { return true; }

int32_t hb_config_get_i32(const char *key, int32_t def)
{
    if (key == NULL) return def;
    for (int i = 0; i < CFG_RAM_SLOTS; i++)
        if (s_cfg[i].used && strcmp(s_cfg[i].k, key) == 0) return s_cfg[i].v;
    return def;
}

hb_result_t hb_config_set_i32(const char *key, int32_t val)
{
    if (key == NULL) return HB_ERR_ARG;
    for (int i = 0; i < CFG_RAM_SLOTS; i++) {
        if (s_cfg[i].used && strcmp(s_cfg[i].k, key) == 0) { s_cfg[i].v = val; return HB_OK; }
        if (!s_cfg[i].used) {
            snprintf(s_cfg[i].k, sizeof s_cfg[i].k, "%s", key);
            s_cfg[i].v = val;
            s_cfg[i].used = true;
            return HB_OK;
        }
    }
    return HB_ERR_NOMEM;
}
