#include "hb_apps.h"
#include "hb_log.h"

hb_result_t hb_app_wifi_register(void);
hb_result_t hb_app_ble_register(void);
hb_result_t hb_app_subghz_register(void);
hb_result_t hb_app_nfc_register(void);
hb_result_t hb_app_ir_register(void);
hb_result_t hb_app_gpio_register(void);
hb_result_t hb_app_sensors_register(void);
hb_result_t hb_app_files_register(void);
hb_result_t hb_app_logs_register(void);
hb_result_t hb_app_monitor_register(void);
hb_result_t hb_app_defense_register(void);
hb_result_t hb_app_deauth_register(void);
hb_result_t hb_app_rogueap_register(void);
hb_result_t hb_app_storm_register(void);
hb_result_t hb_app_neighbour_register(void);
hb_result_t hb_app_my_network_register(void);
hb_result_t hb_app_tracker_register(void);
hb_result_t hb_app_surv_register(void);
hb_result_t hb_app_drone_register(void);
hb_result_t hb_app_spam_register(void);
hb_result_t hb_app_mission_register(void);
hb_result_t hb_app_recon_register(void);
hb_result_t hb_app_settings_register(void);
hb_result_t hb_app_terminal_register(void);
hb_result_t hb_app_csi_register(void);

/* A9: a registration that does not fit used to vanish - the table was full at 24 and the page that did not fit was
 * simply not there, so the launcher and the scenes disagreed about what the build contained and nothing said so. The
 * count is the table's own; the sentence names the page and the number it hit. */
static void note_refused(const char *id, hb_result_t r)
{
    if (r == HB_OK) return;
    HB_LOGE("app", "registry: %s did not register (%s) - the table holds %u", id, hb_result_name(r),
            (unsigned)HB_MAX_APPS);
}

void hb_apps_register_all(void)
{
    // Lab
    note_refused("wifi", hb_app_wifi_register());
    note_refused("ble", hb_app_ble_register());
    note_refused("subghz", hb_app_subghz_register());
    note_refused("nfc", hb_app_nfc_register());
    note_refused("ir", hb_app_ir_register());
    note_refused("gpio", hb_app_gpio_register());
    note_refused("sensors", hb_app_sensors_register());
    // Defensive
    note_refused("defense", hb_app_defense_register());
    note_refused("deauth", hb_app_deauth_register());
    note_refused("rogueap", hb_app_rogueap_register());
    note_refused("storm", hb_app_storm_register());
    note_refused("neighbour", hb_app_neighbour_register());
    note_refused("my_network", hb_app_my_network_register());
    note_refused("tracker", hb_app_tracker_register());
    note_refused("surv", hb_app_surv_register());
    note_refused("drone", hb_app_drone_register());
    note_refused("spam", hb_app_spam_register());
    note_refused("csi", hb_app_csi_register());
    note_refused("monitor", hb_app_monitor_register());
    // Offensive (gated)
    note_refused("mission", hb_app_mission_register());
    note_refused("recon", hb_app_recon_register());
    // System / hardening
    note_refused("files", hb_app_files_register());
    note_refused("logs", hb_app_logs_register());
    note_refused("terminal", hb_app_terminal_register());
    note_refused("settings", hb_app_settings_register());
}
