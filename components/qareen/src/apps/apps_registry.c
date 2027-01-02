#include "hb_apps.h"

void hb_app_wifi_register(void);
void hb_app_ble_register(void);
void hb_app_subghz_register(void);
void hb_app_nfc_register(void);
void hb_app_ir_register(void);
void hb_app_gpio_register(void);
void hb_app_sensors_register(void);
void hb_app_files_register(void);
void hb_app_logs_register(void);
void hb_app_monitor_register(void);
void hb_app_defense_register(void);
void hb_app_deauth_register(void);
void hb_app_rogueap_register(void);
void hb_app_storm_register(void);
void hb_app_neighbour_register(void);
void hb_app_my_network_register(void);
void hb_app_tracker_register(void);
void hb_app_surv_register(void);
void hb_app_drone_register(void);
void hb_app_spam_register(void);
void hb_app_mission_register(void);
void hb_app_recon_register(void);
void hb_app_settings_register(void);
void hb_app_terminal_register(void);
void hb_app_csi_register(void);

void hb_apps_register_all(void)
{
    // Lab
    hb_app_wifi_register();
    hb_app_ble_register();
    hb_app_subghz_register();
    hb_app_nfc_register();
    hb_app_ir_register();
    hb_app_gpio_register();
    hb_app_sensors_register();
    // Defensive
    hb_app_defense_register();
    hb_app_deauth_register();
    hb_app_rogueap_register();
    hb_app_storm_register();
    hb_app_neighbour_register();
    hb_app_my_network_register();
    hb_app_tracker_register();
    hb_app_surv_register();
    hb_app_drone_register();
    hb_app_spam_register();
    hb_app_csi_register();
    hb_app_monitor_register();
    // Offensive (gated)
    hb_app_mission_register();
    hb_app_recon_register();
    // System / hardening
    hb_app_files_register();
    hb_app_logs_register();
    hb_app_terminal_register();
    hb_app_settings_register();
}
