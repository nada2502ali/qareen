# The Qareen platform. Everything the product is lives here: the core services,
# the screens, the applications, the interfaces a board has to provide, and the
# board profiles themselves.
# Item 6: the commit this image was built from. Under idf.py this component cannot derive the source directory -
# CMAKE_SOURCE_DIR is the build directory - so the build script generates the header and passes the directory in the
# environment, and a build that is handed neither is refused rather than guessing a path.
if(DEFINED ENV{HB_GEN_INCLUDE})
  set(HB_GEN_INCLUDE "$ENV{HB_GEN_INCLUDE}")
else()
  set(HB_GEN_INCLUDE "${CMAKE_CURRENT_BINARY_DIR}/gen")
endif()
if(NOT EXISTS "${HB_GEN_INCLUDE}/hb_build.h")
  message(FATAL_ERROR "no hb_build.h in ${HB_GEN_INCLUDE} - the build script generates it before configure (host/tests/device_build.sh), and a build that cannot name its commit does not produce an image")
endif()

idf_component_register(
  SRCS
    "src/qareen.c" "src/core/hb_event.c" "src/core/hb_log.c" "src/core/hb_config.c" "src/core/hb_app.c"
    "src/core/hb_perm.c" "src/core/hb_scope.c" "src/core/hb_gate.c" "src/core/hb_gate_record.c" "src/core/hb_token.c" "src/core/hb_effect.c" "src/core/hb_manifest.c" "src/core/hb_crypto.c" "src/core/hb_seal.c" "src/core/hb_record.c" "src/core/hb_seal_key_names.c" "src/core/hb_efuse_key.c"
    "src/core/hb_chain.c" "src/core/hb_claim.c" "src/core/hb_task.c" "src/core/hb_scanwin.c" "src/core/hb_imagewin.c" "src/core/hb_sys.c"
    "src/core/hb_evidence.c" "src/core/hb_pinmap.c" "src/core/hb_gauge.c" "src/core/hb_ckpt.c" "src/core/hb_bootline.c" "src/core/hb_bootid.c" "src/core/hb_store.c" "src/core/hb_proto.c" "src/core/hb_boottrust.c" "src/core/hb_bootfault.c" "src/core/hb_boottrust_card.c" "src/core/hb_detect.c" "src/core/hb_deauth.c" "src/core/hb_ir.c" "src/core/hb_findings.c" "src/core/hb_finding_record.c" "src/core/hb_baseline.c" "src/core/hb_caps.c" "src/core/hb_oui.c" "src/core/hb_ble_adv.c" "src/core/hb_spam.c" "src/core/hb_session.c" "src/core/hb_card.c" "src/core/hb_tracker.c" "src/core/hb_surv.c" "src/core/hb_rid.c" "src/core/hb_rsn.c" "src/core/hb_region.c" "src/core/hb_trust.c" "src/core/hb_time.c" "src/core/hb_lock.c"
    "src/core/hb_fmt.c" "src/core/hb_pn532.c" "src/core/hb_console.c" "src/core/hb_console_readonly.c" "src/net/hb_netmgr.c" "src/net/hb_web.c" "src/net/hb_web_status.c" "boards/hb_board_profile.c"
    "interfaces/hb_panel.c" "interfaces/hb_hal_board.c" "interfaces/hb_radio.c" "interfaces/hb_hal_wifi.c"
    "interfaces/hb_hal_ble.c" "interfaces/hb_hal_pins.c" "interfaces/hb_board_claims.c" "interfaces/hb_hal_gpio.c" "interfaces/hb_hal_ir.c"
    "interfaces/hb_hal_nfc.c" "interfaces/hb_hal_subghz.c" "interfaces/hb_hal_sensor.c"
    "interfaces/hb_hal_input.c" "interfaces/hb_hal_input_serial.c" "interfaces/hb_hal_storage.c" "interfaces/hb_hal_image.c"
    "interfaces/hb_hal_power.c" "interfaces/hb_hal_net.c"
    "interfaces/hb_hal_host.c" "src/ui/hb_display.c" "src/ui/hb_theme.c" "src/ui/hb_ui.c"
    "src/ui/hb_reader.c" "src/ui/hb_input_indev.c" "src/ui/hb_hold.c"
    "src/ui/hb_widgets.c" "src/ui/hb_icons_sheet.c" "src/ui/fonts/lv_font_montserrat_5.c" "src/ui/fonts/lv_font_montserrat_7.c" "src/ui/fonts/lv_font_hb_12.c" "src/ui/fonts/lv_font_hb_14.c" "src/ui/fonts/lv_font_hb_ar_14.c" "src/ui/hb_bootanim.c" "src/ui/screen_home.c" "src/ui/screen_lock.c" "src/ui/screen_settings.c" "src/ui/screen_caps.c"
    "src/ui/screen_boot.c" "src/ui/screen_recovery.c" "src/apps/hb_apps_ui.c" "src/apps/apps_registry.c" "src/apps/app_wifi.c"
    "src/apps/app_ble.c" "src/apps/app_ir.c" "src/apps/app_nfc.c" "src/apps/app_subghz.c"
    "src/apps/app_gpio.c" "src/apps/app_sensors.c" "src/apps/app_files.c" "src/apps/app_settings.c"
    "src/apps/app_logs.c" "src/apps/app_monitor.c" "src/apps/app_defense.c" "src/apps/app_deauth.c" "src/apps/app_rogueap.c" "src/apps/app_storm.c" "src/apps/app_neighbour.c" "src/apps/app_my_network.c" "src/apps/app_tracker.c" "src/apps/app_surv.c" "src/apps/app_drone.c" "src/apps/app_spam.c" "src/apps/app_mission.c"
    "src/apps/app_recon.c" "src/apps/app_terminal.c" "src/apps/app_csi.c" "src/ui/hb_toolkit.c" "src/core/hb_claims.c"
  INCLUDE_DIRS "src" "src/core" "${HB_GEN_INCLUDE}" "src/ui" "src/apps" "src/net" "interfaces" "boards"
  REQUIRES efuse lvgl mbedtls nvs_flash esp_wifi esp_timer driver esp_driver_usb_serial_jtag esp_adc esp_lcd fatfs vfs app_update json esp_http_server esp_netif esp_psram
  PRIV_REQUIRES bt
)
# The emulator build (idf.py -DSIM_NO_ADC=ON -B build-sim) drops the ADC and
# die-temperature paths: QEMU cannot complete ESP-IDF's SAR self-calibration.
if(SIM_NO_ADC)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE HB_SIM_NO_ADC=1)
endif()
# The serial input backend reads the S3's native USB CDC port (owner's decision 2026-12-10 08:02). The driver is compiled
# into the device build so a board that declares the surface has it; it is installed only on such a board, because
# hb_hal_input_init() calls the serial reader only when the manifest says HB_INPUT_SERIAL.
target_compile_definitions(${COMPONENT_LIB} PRIVATE HB_INPUT_SERIAL_DEVICE=1)

# -Werror=implicit-function-declaration is named rather than implied by -Werror: a call
# with no declaration gets an int return, which truncates a pointer to 32 bits. The
# harness hit exactly that (hb_scope_last_refusal), and a device would hit it the same way.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wno-unused-parameter -Wvla -Werror
  -Werror=implicit-function-declaration -fstack-protector-strong)
