#include "hb_perm.h"
#include "hb_config.h"
#include "hb_log.h"
#include "hb_event.h"

#define KEY "perm_mask"
static uint32_t s_granted;

void hb_perm_init(void)
{
    /* Q734: this defaulted to storage read, storage write and network read, so a config store that would not answer - and
     * a device that had never been asked - both started with three permissions nobody granted. The store cannot tell
     * "never granted" from "could not read" (hb_config_get_i32 answers its default in both cases), and until it can, the
     * default has to be the narrowest grant the device can run with: nothing. A device that does less until its store
     * answers is doing the right thing; a device that does more is the failure this row was filed for. */
    s_granted = (uint32_t)hb_config_get_i32(KEY, 0);
    HB_LOGI("perm", "granted mask 0x%08x%s", (unsigned)s_granted, s_granted ? "" : " (nothing granted)");
}

uint32_t hb_perm_granted(void) { return s_granted; }

/* Q188: the event is a property of the mask changing, not a step each function remembers to
 * take. A grant published HB_EV_PERM_DENIED and both revoke paths published nothing, so the
 * listener the comment promised would have been told the opposite of a grant and been blind
 * to every revocation - and the Settings toggle takes the revoke path half the time. */
static void perm_changed(uint32_t before)
{
    if (s_granted != before) hb_event_publish_simple(HB_EV_PERM_CHANGED, 0, 0);
}

bool hb_perm_check(uint32_t mask) { return (s_granted & mask) == mask; }

hb_result_t hb_perm_grant(uint32_t mask)
{
    const uint32_t before = s_granted;
    const uint32_t want = s_granted | mask;
    /* Audit item 9: the store's answer was dropped and the mask moved anyway, so a refused write left the switch on
     * the glass and the grant gone after a reboot, with the caller told it worked. The store is written first and the
     * mask moves only when the store holds it. */
    if (hb_config_set_i32_proven(KEY, (int32_t)want) != HB_OK) {
        HB_LOGE("perm", "grant 0x%08x did not reach the store: the mask is unchanged", (unsigned)mask);
        return HB_ERR;
    }
    s_granted = want;
    perm_changed(before);
    if (s_granted != before)
        HB_LOGI("perm", "granted 0x%08x -> 0x%08x", (unsigned)mask, (unsigned)s_granted);
    return HB_OK;
}

hb_result_t hb_perm_revoke(uint32_t mask)
{
    const uint32_t before = s_granted;
    const uint32_t want = s_granted & ~mask;
    if (hb_config_set_i32_proven(KEY, (int32_t)want) != HB_OK) {
        HB_LOGE("perm", "revoke 0x%08x did not reach the store: the mask is unchanged", (unsigned)mask);
        return HB_ERR;
    }
    s_granted = want;
    perm_changed(before);
    /* A log line that says "revoked" about a bit that was already clear is a claim about an
     * event that did not happen; a reader auditing the log would count a revocation twice. */
    if (s_granted != before)
        HB_LOGW("perm", "revoked 0x%08x -> 0x%08x", (unsigned)mask, (unsigned)s_granted);
    else
        HB_LOGI("perm", "revoke 0x%08x changed nothing: already clear", (unsigned)mask);
    return HB_OK;
}

void hb_perm_revoke_all(void)
{
    const uint32_t before = s_granted;
    if (hb_config_set_i32_proven(KEY, 0) != HB_OK) {
        HB_LOGE("perm", "revoke-all did not reach the store: the mask is unchanged");
        return;
    }
    s_granted = 0;
    perm_changed(before);
    if (before) HB_LOGW("perm", "all permissions revoked (0x%08x)", (unsigned)before);
    else HB_LOGI("perm", "revoke-all changed nothing: nothing was granted");
}

/* N1: the console's names. One table, and the help line lists what it holds - a command whose argument the help
 * does not name is a command a person has to guess. */
static const struct { const char *name; uint32_t bit; } PERM_NAMES[] = {
    { "storage-r", HB_PERM_STORAGE_R },
    { "storage-w", HB_PERM_STORAGE_W },
    { "net-read",  HB_PERM_NET_READ  },
    { "net-config", HB_PERM_NET_CONFIG },
    { "rf",        HB_PERM_HW_RF     },
    { "gpio",      HB_PERM_HW_GPIO   },
    { "ir",        HB_PERM_HW_IR     },
    { "nfc",       HB_PERM_HW_NFC    },
    { "sys-admin", HB_PERM_SYS_ADMIN },
    { "rf-tx",     HB_PERM_RF_TX     },
};

bool hb_perm_from_name(const char *name, uint32_t *out)
{
    if (!name || !out) return false;
    for (size_t i = 0; i < sizeof PERM_NAMES / sizeof PERM_NAMES[0]; i++) {
        if (!strcmp(name, PERM_NAMES[i].name)) { *out = PERM_NAMES[i].bit; return true; }
    }
    return false;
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
