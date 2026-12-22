#pragma once
#include "hb_types.h"
#include <string.h>

hb_result_t hb_config_init(void);
/* A4: did the store come up at all. The getters answer with their default when it did not - which is right for a
 * reader that only wants a value, and wrong for one that has to tell "no PIN was ever set" from "the store that holds
 * the PIN never opened". A lock that cannot read its own hash must ask for one, not open. */
bool     hb_config_ready(void);
bool     hb_config_get_bool(const char *key, bool def);
int32_t  hb_config_get_i32(const char *key, int32_t def);
hb_result_t hb_config_set_i32(const char *key, int32_t val);
hb_result_t hb_config_set_bool(const char *key, bool val);
hb_result_t hb_config_get_str(const char *key, char *out, size_t n, const char *def);
hb_result_t hb_config_set_str(const char *key, const char *val);
uint32_t hb_config_writes(void);

/* The 18 Dec audit, items 9, 10 and 11: three places wrote a value, dropped the answer, and moved their own state
 * or told the caller it worked. One rule, one place - write, read the destination back, answer only when the store
 * holds the value - and it is here rather than in hb_config.c so the rule can be run against a store that accepts
 * the write and keeps nothing, which no device build can produce on demand. */
static inline hb_result_t hb_config_set_i32_proven(const char *key, int32_t val)
{
    if (hb_config_set_i32(key, val) != HB_OK) return HB_ERR;
    return hb_config_get_i32(key, (int32_t)~val) == val ? HB_OK : HB_ERR;
}

static inline hb_result_t hb_config_set_bool_proven(const char *key, bool val)
{
    if (hb_config_set_bool(key, val) != HB_OK) return HB_ERR;
    return hb_config_get_bool(key, !val) == val ? HB_OK : HB_ERR;
}

/* The largest string the store is asked to hold. A value past it is an argument the caller made, not a store
 * that failed: the two must not arrive as the same answer. */
#define HB_CONFIG_STR_MAX 2048

/* The default is NULL on purpose: a key the store never got answers HB_ERR rather than the caller's own string.
 *
 * The read-back buffer is sized from the value, not fixed: a 128-byte one made every real signing key (~450
 * bytes) read back truncated, compare unequal, and be reported as a store that kept nothing - the store had it
 * whole, and the device then told the operator its trust store was corrupt and to replace a key it never had.
 * The stub's 128 was fixed and this one was not, which is how the row that exists to catch exactly this stayed
 * red for weeks while everyone agreed it was somebody else's. */
static inline hb_result_t hb_config_set_str_proven(const char *key, const char *val)
{
    if (!val) return HB_ERR_ARG;
    const size_t n = strlen(val);
    if (n + 1 > HB_CONFIG_STR_MAX) return HB_ERR_ARG;
    if (hb_config_set_str(key, val) != HB_OK) return HB_ERR;
    char back[HB_CONFIG_STR_MAX];
    if (hb_config_get_str(key, back, n + 1, NULL) != HB_OK) return HB_ERR;
    return strcmp(back, val) == 0 ? HB_OK : HB_ERR;
}
