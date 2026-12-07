#pragma once
#include "hb_types.h"

hb_result_t hb_config_init(void);
bool     hb_config_get_bool(const char *key, bool def);
int32_t  hb_config_get_i32(const char *key, int32_t def);
hb_result_t hb_config_set_i32(const char *key, int32_t val);
hb_result_t hb_config_set_bool(const char *key, bool val);
hb_result_t hb_config_get_str(const char *key, char *out, size_t n, const char *def);
hb_result_t hb_config_set_str(const char *key, const char *val);
hb_result_t hb_config_erase(void);
uint32_t hb_config_writes(void);
