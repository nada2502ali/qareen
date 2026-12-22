#include "hb_config.h"
#include <string.h>
#include <stdio.h>
#include "nvs.h"
#include "nvs_flash.h"

#define NS "hb"
static nvs_handle_t s_h;
static bool s_ready;
static uint32_t s_writes;

hb_result_t hb_config_init(void)
{
    /* Q383 closed: this used to send both of these to nvs_flash_erase() and then return HB_OK, so a
     * device that threw away its PIN, its grants, its case id, its AP secrets and its per-case
     * rollback counts looked exactly like a device that booted. They are not the same repair: a
     * full partition is a full partition, and a partition written by a newer build holds that
     * build's data - erasing it is a downgrade that destroys it. Neither one is done here, and
     * the caller can tell them apart. Nothing here erases: Q349 closed removed the one erase path in
     * the tree, because a wipe with no caller, no confirmation on the glass and no record
     * before it is a liability rather than a capability. */
    const esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES) return HB_ERR_FULL;
    if (err == ESP_ERR_NVS_NEW_VERSION_FOUND) return HB_ERR_VERSION;
    if (err != ESP_OK) return HB_ERR;
    if (nvs_open(NS, NVS_READWRITE, &s_h) != ESP_OK) return HB_ERR;
    s_ready = true;
    return HB_OK;
}

static bool ok(void) { return s_ready; }

bool hb_config_ready(void) { return s_ready; }

bool hb_config_get_bool(const char *key, bool def)
{
    uint8_t v = def ? 1 : 0;
    if (!ok()) return def;
    return nvs_get_u8(s_h, key, &v) == ESP_OK ? v != 0 : def;
}

int32_t hb_config_get_i32(const char *key, int32_t def)
{
    int32_t v = def;
    if (!ok()) return def;
    return nvs_get_i32(s_h, key, &v) == ESP_OK ? v : def;
}

hb_result_t hb_config_set_i32(const char *key, int32_t val)
{
    if (!ok()) return HB_ERR_STATE;
    if (nvs_set_i32(s_h, key, val) != ESP_OK) return HB_ERR;
    s_writes++;
    return nvs_commit(s_h) == ESP_OK ? HB_OK : HB_ERR;
}

hb_result_t hb_config_set_bool(const char *key, bool val)
{
    if (!ok()) return HB_ERR_STATE;
    if (nvs_set_u8(s_h, key, val ? 1 : 0) != ESP_OK) return HB_ERR;
    s_writes++;
    return nvs_commit(s_h) == ESP_OK ? HB_OK : HB_ERR;
}

hb_result_t hb_config_get_str(const char *key, char *out, size_t n, const char *def)
{
    if (!out || n < 2) return HB_ERR_ARG;
    if (def) snprintf(out, n, "%s", def);
    if (!ok()) return def ? HB_OK : HB_ERR_STATE;
    size_t len = n;
    if (nvs_get_str(s_h, key, out, &len) == ESP_OK) return HB_OK;
    return def ? HB_OK : HB_ERR;
}

hb_result_t hb_config_set_str(const char *key, const char *val)
{
    if (!ok() || !val) return HB_ERR_STATE;
    if (nvs_set_str(s_h, key, val) != ESP_OK) return HB_ERR;
    s_writes++;
    return nvs_commit(s_h) == ESP_OK ? HB_OK : HB_ERR;
}

uint32_t hb_config_writes(void) { return s_writes; }
