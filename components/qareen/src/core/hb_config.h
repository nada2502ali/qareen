#pragma once
#include "hb_types.h"

hb_result_t hb_config_init(void);
bool     hb_config_get_bool(const char *key, bool def);
int32_t  hb_config_get_i32(const char *key, int32_t def);
hb_result_t hb_config_set_i32(const char *key, int32_t val);
hb_result_t hb_config_set_bool(const char *key, bool val);
hb_result_t hb_config_get_str(const char *key, char *out, size_t n, const char *def);
hb_result_t hb_config_set_str(const char *key, const char *val);
/* Q383: destroys the PIN, the grants, the case id, the AP secrets and the per-case high-water
 * rollback counts. It is the only path in the tree that erases, and nothing on a boot path calls
 * it - hb_config_init() returns HB_ERR_FULL or HB_ERR_VERSION and leaves the partition alone. */
hb_result_t hb_config_erase(void);
uint32_t hb_config_writes(void);
