idf_component_register(
  SRCS
    "main.c"
    "core/hb_event.c" "core/hb_log.c" "core/hb_config.c" "core/hb_app.c"
    "core/hb_perm.c" "core/hb_scope.c" "core/hb_manifest.c" "core/hb_crypto.c" "core/hb_chain.c" "core/hb_claim.c" "core/hb_task.c" "core/hb_sys.c" "core/hb_evidence.c" "core/hb_rsn.c" "core/hb_time.c" "core/hb_lock.c" "core/hb_console.c" "net/hb_netmgr.c" "net/hb_web.c"
    "hal/hb_board_profile.c" "hal/hb_panel.c"
    "hal/hb_hal_board.c" "hal/hb_hal_wifi.c" "hal/hb_hal_ble.c" "hal/hb_hal_gpio.c"
    "hal/hb_hal_ir.c" "hal/hb_hal_nfc.c" "hal/hb_hal_subghz.c" "hal/hb_hal_sensor.c" "hal/hb_hal_input.c"
    "hal/hb_hal_storage.c" "hal/hb_hal_power.c" "hal/hb_hal_host.c"
    "ui/hb_display.c" "ui/hb_theme.c" "ui/hb_ui.c" "ui/hb_widgets.c" "ui/screen_home.c" "ui/screen_lock.c"
    "ui/screen_settings.c" "ui/screen_boot.c"
    "apps/hb_apps_ui.c" "apps/apps_registry.c" "apps/app_wifi.c" "apps/app_ble.c" "apps/app_ir.c" "apps/app_nfc.c" "apps/app_subghz.c"
    "apps/app_gpio.c" "apps/app_sensors.c" "apps/app_files.c" "apps/app_settings.c"
    "apps/app_logs.c" "apps/app_monitor.c" "apps/app_defense.c" "apps/app_mission.c"
    "apps/app_recon.c" "apps/app_terminal.c"
    "ui/hb_toolkit.c" "core/hb_claims.c"
    "ui/hb_font_5x8.c" "ui/hb_font_6x12.c" "ui/hb_font_8x16.c"
    "ui/hb_font_12x24.c" "ui/hb_font_16x32.c" "ui/hb_font_32x64.c"
  INCLUDE_DIRS "." "core" "hal" "ui" "apps" "net"
  REQUIRES lvgl mbedtls nvs_flash esp_wifi esp_timer driver esp_adc esp_lcd fatfs vfs app_update json esp_http_server esp_netif
  PRIV_REQUIRES bt
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-unused-parameter -Wvla -Werror -fstack-protector-strong)
