#include "hb_perm.h"
#include "hb_config.h"
#include "hb_log.h"
#include "hb_event.h"

#define KEY "perm_mask"
static uint32_t s_granted;

void hb_perm_init(void)
{
    s_granted = (uint32_t)hb_config_get_i32(KEY, (int32_t)(HB_PERM_STORAGE_R | HB_PERM_STORAGE_W | HB_PERM_NET_READ));
    HB_LOGI("perm", "granted mask 0x%08x", (unsigned)s_granted);
}

uint32_t hb_perm_granted(void) { return s_granted; }

bool hb_perm_check(uint32_t mask) { return (s_granted & mask) == mask; }

hb_result_t hb_perm_grant(uint32_t mask)
{
    uint32_t before = s_granted;
    s_granted |= mask;
    hb_config_set_i32(KEY, (int32_t)s_granted);
    if (s_granted != before) {
        hb_event_publish_simple(HB_EV_PERM_CHANGED, 0, 0);  // listeners refresh permission views
        HB_LOGI("perm", "granted 0x%08x -> 0x%08x", (unsigned)mask, (unsigned)s_granted);
    }
    return HB_OK;
}

hb_result_t hb_perm_revoke(uint32_t mask)
{
    s_granted &= ~mask;
    hb_config_set_i32(KEY, (int32_t)s_granted);
    HB_LOGW("perm", "revoked 0x%08x -> 0x%08x", (unsigned)mask, (unsigned)s_granted);
    return HB_OK;
}

void hb_perm_revoke_all(void)
{
    s_granted = 0;
    hb_config_set_i32(KEY, 0);
    HB_LOGW("perm", "all permissions revoked");
}

const char *hb_perm_name(uint32_t bit)
{
    switch (bit) {
    case HB_PERM_STORAGE_R: return "Storage read";
    case HB_PERM_STORAGE_W: return "Storage write";
    case HB_PERM_NET_READ: return "Network read";
    case HB_PERM_NET_CONFIG: return "Network config";
    case HB_PERM_HW_RF: return "RF module";
    case HB_PERM_HW_GPIO: return "GPIO";
    case HB_PERM_HW_IR: return "Infrared";
    case HB_PERM_HW_NFC: return "NFC reader";
    case HB_PERM_SYS_ADMIN: return "System admin";
    case HB_PERM_RF_TX: return "Radio transmit";
    default: return "?";
    }
}
