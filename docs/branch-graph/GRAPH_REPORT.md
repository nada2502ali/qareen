# Graph Report - src  (2026-12-08)

## Corpus Check
- cluster-only mode — file stats not available

## Summary
- 2094 nodes · 5681 edges · 116 communities (104 shown, 12 thin omitted)
- Extraction: 77% EXTRACTED · 23% INFERRED · 0% AMBIGUOUS · INFERRED: 1310 edges (avg confidence: 0.85)
- Token cost: 0 input · 0 output

## Community Hubs (Navigation)
- hb_evidence.c
- hb_detect.c
- hb_hal_wifi.c
- hb_lock.c
- hb_toolkit.c
- gen_icons.py
- hb_fonts
- qareen_start
- hb_radio.c
- hb_hal_host.c
- hb_log.h
- render/stubs.c
- hb_claims.h
- hb_log.c
- hb_crypto.c
- stdint
- env.sh
- stdio
- hb_widgets.c
- hb_gate.h
- re
- hb_appbox.c
- hb_apps_ui.c
- main
- test_token.c
- esp_timer_get_time
- dump
- main_render.c
- hb_effect_t
- hb_result_t
- stub_hal.c
- app_wifi.c
- string
- hb_vault.c
- hb_panel.c
- hb_ui_init
- json
- os
- hb_board_profile.c
- hb_ui.c
- main
- FreeRTOS.h
- hb_hal_ir_send_nec_target
- hb_boottrust.h
- hb_app.c
- main
- hb_hex
- test_console_gate.c
- hb_hal_ble.c
- hb_hal_board.c
- hb_hal_input.c
- hb_hal_storage.c
- hb_boot_trust_check
- check_console.py
- hb_hal_radio_owner
- app_terminal.c
- hb_token.c
- hb_hal_pins.c
- app_gpio.c
- hb_ui_open_app
- hb_boot_state_t
- hb_label
- render
- hb_store.c
- check_layout.py
- sys
- main
- fill/stubs.c
- main
- hb_task.c
- hb_appbox_begin
- run
- hb_event.c
- mutation.py
- hb_hal_sensor.c
- hb_ui_show_home
- hb_proto.c
- check_codes.py
- xSemaphoreTake
- hb_scope_init
- main
- check_callers.py
- hb_hal_power.c
- hb_trust.c
- hb_px_blit
- cap_drop
- start_monitor
- hb_strip_fit.h
- lv_obj_t
- check_more.py
- check_prints.py
- runlist.py
- hb_result_name
- hb_caps.c
- test_log.c
- hb_hal_nfc.c
- hb_scope_confirmed
- hb_event_subscribe
- test_authority.c
- test_claims.c
- hb_board_claim_pins
- authority_plants.sh
- hb_board_t
- hb_module_t
- hb_cap_t
- refresh
- record_state
- fill_plants.sh
- run.sh
- probe.sh
- hb_wifi_ap_t
- hb_screen_home_first
- check_excluded_compiles.sh
- snapshot.sh

## God Nodes (most connected - your core abstractions)
1. `main()` - 74 edges
2. `hb_fonts()` - 43 edges
3. `run()` - 43 edges
4. `dump()` - 32 edges
5. `hb_ui_open_app()` - 32 edges
6. `hb_hex()` - 28 edges
7. `hb_screen_home_build()` - 27 edges
8. `main()` - 27 edges
9. `hb_label()` - 26 edges
10. `hb_effect_t` - 26 edges

## Surprising Connections (you probably didn't know these)
- `main()` --calls--> `hb_app_foreground()`  [INFERRED]
  host/render/main_render.c → components/qareen/src/core/hb_app.c
- `main()` --calls--> `hb_apps_register_all()`  [INFERRED]
  host/render/main_render.c → components/qareen/src/apps/apps_registry.c
- `main()` --calls--> `hb_chain_append()`  [INFERRED]
  host/tests/test_crypto.c → components/qareen/src/core/hb_chain.c
- `main()` --calls--> `hb_chain_init()`  [INFERRED]
  host/tests/test_crypto.c → components/qareen/src/core/hb_chain.c
- `main()` --calls--> `hb_chain_step()`  [INFERRED]
  host/tests/test_crypto.c → components/qareen/src/core/hb_chain.c

## Import Cycles
- None detected.

## Communities (116 total, 12 thin omitted)

### Community 0 - "hb_evidence.c"
Cohesion: 0.05
Nodes (69): hb_app_ble_register(), hb_app_csi_register(), hb_app_defense_register(), hb_app_files_register(), hb_app_gpio_register(), hb_app_ir_register(), hb_app_mission_register(), hb_app_monitor_register() (+61 more)

### Community 1 - "hb_detect.c"
Cohesion: 0.06
Nodes (60): hb_hal_wifi_capture_stats(), hb_hal_radio_kill_reason(), hb_hal_radio_killed(), frame_cb(), refresh(), hb_baseline_body(), proof_value(), hb_detect_claim_from_rules() (+52 more)

### Community 2 - "hb_hal_wifi.c"
Cohesion: 0.06
Nodes (52): cap_drop(), cap_hold_find(), cap_take(), csi_rx(), ensure_ap_netif(), ensure_init(), hb_hal_wifi_ap_config(), hb_hal_wifi_csi() (+44 more)

### Community 3 - "hb_lock.c"
Cohesion: 0.09
Nodes (36): body_drive(), body_join(), body_lock_clear(), body_lock_set(), body_perm_revoke_all(), body_reboot(), body_scope(), hb_effect_proof_set() (+28 more)

### Community 4 - "hb_toolkit.c"
Cohesion: 0.11
Nodes (37): tick_cb(), hb_font_for_cell(), hb_font_num(), bars_draw_cb(), ellipsis_for(), footer_draw_cb(), hb_footer(), hb_geo() (+29 more)

### Community 5 - "gen_icons.py"
Cohesion: 0.06
Nodes (6): build(), contact_sheet(), emit_logo(), ghost(), Grid, logo_sheet()

### Community 6 - "hb_fonts"
Cohesion: 0.13
Nodes (26): hb_hal_ir_detector_snapshot(), view(), view(), view(), view(), view(), view(), view() (+18 more)

### Community 7 - "qareen_start"
Cohesion: 0.08
Nodes (28): hb_hal_board_psram_total_kb(), hb_hal_ir_present(), hb_boot_fault(), hb_boot_fault_headline(), hb_boot_fault_headline_get(), hb_boot_fault_note(), hb_boot_fault_result(), hb_sys_init() (+20 more)

### Community 8 - "hb_radio.c"
Cohesion: 0.11
Nodes (30): hb_blind_window_t, hb_radio_mode_t, blind_close_all(), blind_open(), first_live(), free_slot(), hb_hal_capture_lease_live(), hb_hal_capture_owner() (+22 more)

### Community 9 - "hb_hal_host.c"
Cohesion: 0.08
Nodes (16): hb_hal_ble_scan(), hb_hal_gpio_config(), hb_hal_gpio_read(), hb_hal_gpio_write(), hb_hal_nfc_poll(), hb_hal_power_battery(), hb_hal_power_temp(), hb_hal_radio_wifi_mode() (+8 more)

### Community 11 - "render/stubs.c"
Cohesion: 0.07
Nodes (9): cfg_lookup(), hb_config_get_bool(), hb_config_get_str(), hb_display_attach_group(), hb_lock_set_fake(), hb_task_cancel(), hb_task_finish(), hb_task_should_stop() (+1 more)

### Community 12 - "hb_claims.h"
Cohesion: 0.13
Nodes (27): stat_row(), hb_app_claim_t, hb_cap_state_name(), hb_cap_state_short(), hb_cap_state_t, hb_claim_axes(), hb_claim_count_state(), hb_claim_state() (+19 more)

### Community 13 - "hb_log.c"
Cohesion: 0.14
Nodes (27): scan_event_handler(), clear_cb(), hb_app_logs_register(), refresh(), toggle_cb(), hb_log_clear(), hb_log_count(), hb_log_dropped() (+19 more)

### Community 14 - "hb_crypto.c"
Cohesion: 0.12
Nodes (16): find_evidence_key(), find_manifest_key(), hb_crypto_evidence_keys(), hb_crypto_keys(), hb_crypto_sign(), hb_crypto_sign_rsa(), hb_crypto_verify_msg(), hb_evidence_head_verify() (+8 more)

### Community 15 - "stdint"
Cohesion: 0.14
Nodes (3): hop_channel(), poll_cb(), hb_proto_domain_t

### Community 16 - "env.sh"
Cohesion: 0.10
Nodes (21): build_feature_map.sh script, p(), callers.sh script, fail(), check-tools.sh script, coverage.sh script, cpg.sh script, die() (+13 more)

### Community 17 - "stdio"
Cohesion: 0.12
Nodes (11): hb_dev_t, hb_input_kind_t, hb_panel_bus_t, hb_key_t, hb_hal_subghz_present(), hb_hal_subghz_status(), module_present(), root_deleted_cb() (+3 more)

### Community 18 - "hb_widgets.c"
Cohesion: 0.18
Nodes (24): hb_radio_mode_name(), hb_card(), hb_chip(), hb_chip_set_text(), hb_gauge(), hb_icon(), hb_icon_from_key(), hb_logo() (+16 more)

### Community 19 - "hb_gate.h"
Cohesion: 0.16
Nodes (20): hb_claim_by_id(), hb_gate_decision_name(), hb_gate_effect_authorities(), hb_gate_effect_claim(), hb_gate_effect_perm(), hb_gate_eval(), hb_gate_inputs_t, hb_gate_record_fields_t (+12 more)

### Community 20 - "re"
Cohesion: 0.14
Nodes (15): main(), declared(), main(), linked_families(), main(), named_sizes(), paragraphs(), sdk_font_sizes() (+7 more)

### Community 21 - "hb_appbox.c"
Cohesion: 0.18
Nodes (23): show_list(), show_options(), box_free_cb(), counter_update(), ctx_of(), hb_appbox_body(), hb_appbox_body_show(), hb_appbox_current() (+15 more)

### Community 22 - "hb_apps_ui.c"
Cohesion: 0.14
Nodes (20): fit_name(), list_dir(), refresh(), refresh_cb(), refresh(), refresh_cb(), fit_note(), hb_app_bar_check() (+12 more)

### Community 23 - "main"
Cohesion: 0.14
Nodes (16): hb_c2_classify(), hb_interference_class_name(), hb_interference_classify(), hb_interference_format(), hb_interference_reset(), hb_interference_retained(), hb_interference_total(), retain() (+8 more)

### Community 24 - "test_token.c"
Cohesion: 0.12
Nodes (16): hb_time_clock(), hb_token_covers(), hb_token_id_hex(), hb_token_status_name(), hb_token_verify(), hb_time_clock(), hb_token_covers(), build() (+8 more)

### Community 25 - "esp_timer_get_time"
Cohesion: 0.13
Nodes (22): now_ms(), now_ms(), cmd_scope(), token_covers(), hb_scope_active(), hb_scope_begin(), hb_scope_bound_line(), hb_scope_current() (+14 more)

### Community 26 - "dump"
Cohesion: 0.09
Nodes (22): hb_app_bar_overflow(), hb_app_body_bottom(), hb_app_body_bottom_reset(), hb_app_fit_note(), hb_app_label_overflow(), hb_app_scroll_px(), hb_app_short_px(), hb_ui_activity_height() (+14 more)

### Community 27 - "main_render.c"
Cohesion: 0.17
Nodes (7): hb_lay_kind_t, hb_tile_cfg_t, contrast(), contrast_table(), luminance(), mark_check(), srgb_lin()

### Community 28 - "hb_effect_t"
Cohesion: 0.22
Nodes (21): hb_effect_record(), hb_effect_record_ungated(), hb_effect_run_gated(), write_record(), gate_check_inner(), hb_authority_t, hb_effect_t, hb_gate_authority_name() (+13 more)

### Community 29 - "hb_result_t"
Cohesion: 0.10
Nodes (22): cfg_store(), hb_config_erase(), hb_config_init(), hb_config_set_bool(), hb_config_set_i32(), hb_config_set_str(), hb_crypto_verify_msg(), hb_event_init() (+14 more)

### Community 30 - "stub_hal.c"
Cohesion: 0.11
Nodes (12): hb_lock_set(), hb_config_get_i32(), hb_config_get_str(), hb_config_set_i32(), hb_config_set_str(), hb_hal_storage_usage(), hb_scope_current(), stub_config_erase() (+4 more)

### Community 31 - "app_wifi.c"
Cohesion: 0.17
Nodes (18): auto_arm(), auto_cb(), back_cb(), chart_cb(), cycle_cb(), join_cb(), keep(), pick_cb() (+10 more)

### Community 32 - "string"
Cohesion: 0.13
Nodes (6): hb_c2_class_name(), xSemaphoreCreateMutex(), xSemaphoreGive(), xSemaphoreTake(), check(), main()

### Community 33 - "hb_vault.c"
Cohesion: 0.23
Nodes (17): aead_tag(), chacha_block(), chacha_xor(), find(), hb_vault_delete(), hb_vault_get(), hb_vault_init(), hb_vault_purge_expired() (+9 more)

### Community 34 - "hb_panel.c"
Cohesion: 0.15
Nodes (12): hb_profile_active(), gpio_out(), hb_panel_backlight(), hb_panel_flush(), hb_panel_height(), hb_panel_init(), hb_panel_ready(), hb_panel_width() (+4 more)

### Community 35 - "hb_ui_init"
Cohesion: 0.15
Nodes (18): hb_app_region_h(), hb_display_attach_group(), axes_rows_needed(), hb_ui_action_bar(), hb_ui_activity(), hb_ui_app_region(), hb_ui_app_region_max(), hb_ui_header() (+10 more)

### Community 36 - "json"
Cohesion: 0.16
Nodes (8): main(), host_set(), ensure_mint(), field(), main(), mint(), run(), main()

### Community 37 - "os"
Cohesion: 0.17
Nodes (8): clock_row(), frame(), main(), strip_label(), main(), check(), sweep.sh script, main()

### Community 38 - "hb_board_profile.c"
Cohesion: 0.15
Nodes (14): hb_board_profile_t, hb_profile_all(), hb_profile_built(), hb_profile_init(), hb_profile_missing(), hb_profile_report_found(), hb_size_class_for(), hb_size_class_name() (+6 more)

### Community 39 - "hb_ui.c"
Cohesion: 0.16
Nodes (16): hb_app_tick(), hb_claim_for_app(), app_chip_cb(), hb_ui_activity_refresh(), hb_ui_boot(), hb_ui_refresh_settings(), hb_ui_show_caps(), hb_ui_show_claim() (+8 more)

### Community 40 - "main"
Cohesion: 0.12
Nodes (20): hb_console_line(), hb_evidence_in_flight(), hb_evidence_in_flight_peak(), hb_evidence_case(), hb_evidence_case_begin(), hb_evidence_count(), hb_evidence_init(), hb_evidence_write() (+12 more)

### Community 41 - "FreeRTOS.h"
Cohesion: 0.15
Nodes (6): xSemaphoreCreateMutex(), xSemaphoreGive(), xSemaphoreTake(), xSemaphoreCreateMutex(), xSemaphoreGive(), xSemaphoreTake()

### Community 42 - "hb_hal_ir_send_nec_target"
Cohesion: 0.24
Nodes (13): hb_hal_ir_detect_nec(), hb_hal_ir_send_nec(), hb_hal_ir_send_nec_target(), hb_ir_declaration(), hb_ir_declaration_valid(), hb_ir_decode_nec(), hb_ir_detector_feed(), hb_ir_encode_nec() (+5 more)

### Community 43 - "hb_boottrust.h"
Cohesion: 0.19
Nodes (7): check(), main(), main(), put16(), put32(), put64(), slurp()

### Community 44 - "hb_app.c"
Cohesion: 0.18
Nodes (12): find_slot(), hb_app_arm(), hb_app_at(), hb_app_find(), hb_app_foreground(), hb_app_is_armed(), hb_app_launch(), hb_app_note_crash() (+4 more)

### Community 45 - "main"
Cohesion: 0.22
Nodes (13): hb_boot_trust_eval(), hb_crypto_strerror(), get_u32(), hb_manifest_check_image(), hb_manifest_check_rollback(), hb_manifest_check_target(), hb_manifest_decode(), hb_manifest_encode() (+5 more)

### Community 46 - "hb_hex"
Cohesion: 0.14
Nodes (12): hb_boot_step_t, hb_face_t, hb_faces_t, hb_geo_t, hb_pal_signal_t, hb_geo_for(), hb_hex(), hb_theme_card() (+4 more)

### Community 47 - "test_console_gate.c"
Cohesion: 0.14
Nodes (7): hb_netmgr_effect_ap_off(), hb_netmgr_effect_ap_on(), hb_netmgr_effect_xfer_off(), hb_netmgr_effect_xfer_on(), hb_netmgr_join(), hb_scope_current(), hb_scope_install_token_file()

### Community 48 - "hb_hal_ble.c"
Cohesion: 0.12
Nodes (7): disc_cb(), hb_hal_ble_results(), hb_hal_ble_scan(), store_dev(), hb_ble_dev_t, hb_hal_ble_results(), vTaskDelay()

### Community 49 - "hb_hal_board.c"
Cohesion: 0.15
Nodes (9): hb_profile_confirmed(), add_mod(), cc1101_read_reg(), hb_hal_init(), hb_hal_rescan(), hb_hal_unit_id(), i2c_probe(), unit_id_from_mac() (+1 more)

### Community 50 - "hb_hal_input.c"
Cohesion: 0.22
Nodes (13): hb_input_state_t, hb_hal_input_init(), hb_hal_input_poll(), hb_hal_input_present(), kb_emit(), kb_i2c_read(), kb_init(), kb_pick() (+5 more)

### Community 51 - "hb_hal_storage.c"
Cohesion: 0.14
Nodes (11): hb_storage_may_format(), hb_storage_state_t, hb_hal_storage_state(), hb_storage_state_name(), hb_hal_storage_mount(), hb_hal_storage_state(), hb_hal_storage_usage(), hb_storage_state_name() (+3 more)

### Community 52 - "hb_boot_trust_check"
Cohesion: 0.14
Nodes (14): hb_app_count(), hb_boot_trust_check(), slurp(), hb_boot_sig_len_ok(), hb_boot_sig_range_str(), hb_crypto_sig_len_for_key(), boot_sequence(), check() (+6 more)

### Community 53 - "check_console.py"
Cohesion: 0.18
Nodes (9): dispatch_blocks(), dispatch_commands(), gated_section(), help_body(), help_commands(), help_lines(), inventory_row(), main() (+1 more)

### Community 54 - "hb_hal_radio_owner"
Cohesion: 0.14
Nodes (11): hb_hal_radio_mode(), hb_hal_radio_owner(), refresh(), refresh_cb(), poll_cb(), cmd_radio(), info(), hb_event_dropped() (+3 more)

### Community 55 - "app_terminal.c"
Cohesion: 0.18
Nodes (10): cmd_apps(), cmd_help(), cmd_hw(), cmd_logs(), cmd_status(), make_cb(), out(), run() (+2 more)

### Community 56 - "hb_token.c"
Cohesion: 0.23
Nodes (10): bswap32(), copy_field(), hb_token_covers(), hb_token_id_hex(), hb_token_parse_cidr(), hb_token_status_name(), hb_token_verify(), rd16() (+2 more)

### Community 57 - "hb_hal_pins.c"
Cohesion: 0.30
Nodes (13): hb_pin_role_t, hb_hal_pin_claim(), hb_hal_pin_claim_role(), hb_hal_pin_claimed_list(), hb_hal_pin_free(), hb_hal_pin_release(), hb_hal_pin_release_role(), hb_hal_pin_reset() (+5 more)

### Community 58 - "app_gpio.c"
Cohesion: 0.28
Nodes (12): claim_next(), drive_cb(), pin_cb(), read_cb(), say(), say2(), set_level_text(), stop() (+4 more)

### Community 59 - "hb_ui_open_app"
Cohesion: 0.19
Nodes (14): hb_app_fit_reset(), activity_height(), apply_budget(), axes_draw(), axes_fits(), column_overflows(), cur_actions_used(), fit_workspace() (+6 more)

### Community 60 - "hb_boot_state_t"
Cohesion: 0.14
Nodes (13): hb_boot_trust_state(), hb_boot_requires_recovery(), hb_boot_state_for_verify(), hb_boot_state_name(), hb_boot_state_t, hb_console_start(), boot_key(), copy_for() (+5 more)

### Community 61 - "hb_label"
Cohesion: 0.22
Nodes (12): hb_fit_line(), hb_font_has(), hb_kv_row(), hb_label(), hb_text_first_missing(), face_class(), faces(), hb_screen_boot_build() (+4 more)

### Community 62 - "render"
Cohesion: 0.27
Nodes (12): end_cb(), end_no_cb(), end_yes_cb(), evidence_cb(), install_cb(), new_scope_cb(), render(), hb_gate_refusals() (+4 more)

### Community 63 - "hb_store.c"
Cohesion: 0.27
Nodes (9): get32(), hb_cap_decode(), hb_cap_encode(), hb_cap_kind_dir(), hb_cap_path(), hb_cap_read(), hb_cap_write(), hb_store_sync_dir() (+1 more)

### Community 64 - "check_layout.py"
Cohesion: 0.22
Nodes (7): check_frame(), fail(), label_matches(), main(), selftest(), base(), one()

### Community 65 - "sys"
Cohesion: 0.22
Nodes (6): device_set(), excluded(), emit_field(), load(), main(), render()

### Community 66 - "main"
Cohesion: 0.19
Nodes (11): hb_tile_label(), hb_ui_group(), dump_texts(), find_clickable_with_text(), geom_tree(), main(), mark_dump(), settle() (+3 more)

### Community 67 - "fill/stubs.c"
Cohesion: 0.18
Nodes (4): hb_crypto_verify_msg(), hb_event_publish_simple(), hb_log_write(), hb_token_parse_cidr()

### Community 68 - "main"
Cohesion: 0.26
Nodes (8): hb_hal_gpio_config(), hb_hal_gpio_read(), hb_hal_gpio_write(), hb_hal_pin_claimed(), hb_hal_pin_owner(), check(), declared(), main()

### Community 69 - "hb_task.c"
Cohesion: 0.21
Nodes (7): scan_cb(), stop(), stop(), hb_task_cancel(), hb_task_finish(), hb_task_should_stop(), hb_task_start()

### Community 70 - "hb_appbox_begin"
Cohesion: 0.20
Nodes (9): view(), chip(), hb_appbox_begin(), text_width(), hb_bars(), hb_ui_app_axes_text(), hb_ui_app_chip_color(), hb_ui_app_chip_text() (+1 more)

### Community 71 - "run"
Cohesion: 0.21
Nodes (11): console_task(), console_write(), console_write_effect(), help(), run(), sec_class(), hb_detect_reset(), hb_evidence_case() (+3 more)

### Community 72 - "hb_event.c"
Cohesion: 0.21
Nodes (5): hb_event_init(), hb_event_publish(), hb_event_published(), hb_event_subscribe(), hb_event_unsubscribe()

### Community 73 - "mutation.py"
Cohesion: 0.23
Nodes (5): build(), changed_lines(), deps_of(), main(), objhash()

### Community 74 - "hb_hal_sensor.c"
Cohesion: 0.31
Nodes (8): build_list(), crc8(), driver_for(), hb_hal_sensor_chip(), hb_hal_sensor_count(), hb_hal_sensor_has_driver(), hb_hal_sensor_read(), sht3x_read()

### Community 75 - "hb_ui_show_home"
Cohesion: 0.24
Nodes (9): hb_app_set_foreground(), hb_app_stop(), back_cb(), hb_ui_after_boot(), hb_ui_back(), hb_ui_show_home(), hb_ui_show_recovery(), recovery_continue_cb() (+1 more)

### Community 76 - "hb_proto.c"
Cohesion: 0.38
Nodes (8): hb_proto_by_id(), hb_proto_decode(), hb_proto_encode(), hb_proto_t, hb_proto_table(), near(), main(), LLVMFuzzerTestOneInput()

### Community 77 - "check_codes.py"
Cohesion: 0.29
Nodes (5): codes(), console_arms(), main(), unnamed(), unreadable()

### Community 78 - "xSemaphoreTake"
Cohesion: 0.36
Nodes (8): hb_lease_t, hb_hal_capture_acquire(), hb_hal_capture_release(), hb_hal_radio_kill(), hb_hal_radio_rearm(), lock_init(), xSemaphoreCreateMutex(), xSemaphoreTake()

### Community 79 - "hb_scope_init"
Cohesion: 0.28
Nodes (5): hb_scope_init(), main(), main(), main(), hb_scope_confirmed()

### Community 80 - "main"
Cohesion: 0.28
Nodes (8): hb_lock_clear(), hb_lock_is_set(), hb_lock_tries_left(), hb_lock_verify(), hb_lock_wait_s(), check(), main(), wait_is()

### Community 81 - "check_callers.py"
Cohesion: 0.36
Nodes (5): baseline(), definitions(), exempt(), main(), strip_code()

### Community 82 - "hb_hal_power.c"
Cohesion: 0.29
Nodes (3): hb_adc1_channel_for_pin(), hb_hal_power_battery(), hb_hal_power_temp()

### Community 83 - "hb_trust.c"
Cohesion: 0.32
Nodes (3): hb_trust_decide(), hb_trust_refusal(), hb_trust_state_name()

### Community 84 - "hb_px_blit"
Cohesion: 0.36
Nodes (5): hb_ctx_free_cb(), hb_px_blit(), icon_draw_cb(), logo_draw_cb(), logo_layer()

### Community 86 - "cap_drop"
Cohesion: 0.38
Nodes (6): cap_drop(), cap_hold_find(), cap_take(), hb_hal_wifi_csi(), hb_hal_wifi_promiscuous(), hb_hal_wifi_set_channel()

### Community 87 - "start_monitor"
Cohesion: 0.38
Nodes (6): release_lease(), start(), start_monitor(), stop(), stop_monitor(), toggle_cb()

### Community 88 - "hb_strip_fit.h"
Cohesion: 0.43
Nodes (5): hb_strip_bits(), hb_strip_first_report(), hb_strip_step_changes(), hb_strip_missing_steps(), main()

### Community 89 - "lv_obj_t"
Cohesion: 0.62
Nodes (6): fit_boxes(), hb_ui_content(), hb_ui_snap_page(), snap_clipped(), snap_edge(), snap_workspace()

### Community 90 - "check_more.py"
Cohesion: 0.43
Nodes (4): listrows(), load(), main(), rows()

### Community 91 - "check_prints.py"
Cohesion: 0.38
Nodes (3): main(), strip_comments(), strip_host_only()

### Community 92 - "runlist.py"
Cohesion: 0.38
Nodes (3): excluded(), excluded(), suites()

### Community 93 - "hb_result_name"
Cohesion: 0.33
Nodes (3): baseline_cb(), hb_baseline_set(), hb_result_name()

### Community 94 - "hb_caps.c"
Cohesion: 0.53
Nodes (4): hb_caps_active(), hb_caps_app_available(), hb_caps_has(), hb_caps_hidden_count()

### Community 95 - "test_log.c"
Cohesion: 0.47
Nodes (4): check(), xSemaphoreCreateMutex(), xSemaphoreGive(), xSemaphoreTake()

### Community 96 - "hb_hal_nfc.c"
Cohesion: 0.60
Nodes (3): hb_hal_nfc_poll(), hb_hal_nfc_present(), module_present()

### Community 97 - "hb_scope_confirmed"
Cohesion: 0.50
Nodes (4): check_cb(), render(), hb_scope_allows(), hb_scope_confirmed()

### Community 98 - "hb_event_subscribe"
Cohesion: 0.40
Nodes (3): hb_event_publish_simple(), hb_event_subscribe(), hb_event_unsubscribe()

### Community 99 - "test_authority.c"
Cohesion: 0.80
Nodes (4): check(), eval(), full(), main()

### Community 100 - "test_claims.c"
Cohesion: 0.70
Nodes (4): cited_by_some_effect(), declared_uncited(), expect(), main()

### Community 101 - "hb_board_claim_pins"
Cohesion: 0.67
Nodes (3): claim(), hb_board_claim_pins(), hb_hal_init()

### Community 102 - "authority_plants.sh"
Cohesion: 0.83
Nodes (3): plant(), run(), authority_plants.sh script

### Community 103 - "hb_board_t"
Cohesion: 0.67
Nodes (3): hb_hal_board(), hb_board_t, hb_hal_board()

### Community 104 - "hb_module_t"
Cohesion: 0.67
Nodes (3): hb_hal_modules(), hb_module_t, hb_hal_modules()

### Community 105 - "hb_cap_t"
Cohesion: 0.67
Nodes (3): hb_cap_t, hb_hal_wifi_state(), hb_hal_wifi_state()

## Knowledge Gaps
- **5 isolated node(s):** `HB_CARD_ROOT`, `PATH`, `GV`, `JAVA_HOME`, `JOERN`
  These have ≤1 connection - possible missing edges. (Counts symbols only; 365 node(s) total have ≤1 connection when file, concept and rationale nodes are included.)
- **12 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `main()` connect `main` to `hb_evidence.c`, `hb_lock.c`, `hb_toolkit.c`, `hb_fonts`, `qareen_start`, `hb_radio.c`, `render/stubs.c`, `hb_claims.h`, `hb_log.c`, `hb_widgets.c`, `hb_appbox.c`, `dump`, `main_render.c`, `hb_result_t`, `hb_ui_init`, `hb_ui.c`, `hb_app.c`, `hb_boot_trust_check`, `hb_hal_radio_owner`, `app_gpio.c`, `hb_ui_open_app`, `hb_label`, `render`, `hb_appbox_begin`, `hb_ui_show_home`, `main`, `hb_caps.c`?**
  _High betweenness centrality (0.041) - this node is a cross-community bridge._
- **Are the 61 inferred relationships involving `main()` (e.g. with `hb_radio_mode_name()` and `hb_hal_radio_acquire()`) actually correct?**
  _`main()` has 61 INFERRED edges - model-reasoned connections that need verification._
- **What connects `HB_CARD_ROOT`, `PATH`, `GV` to the rest of the system?**
  _5 weakly-connected nodes found - possible missing edges._
- **Should `hb_evidence.c` be split into smaller, more focused modules?**
  _Cohesion score 0.05266106442577031 - nodes in this community are weakly interconnected._
- **Why does `frame()` connect `os` to `FreeRTOS.h`, `json`?**
  _High betweenness centrality (0.019) - this node is a cross-community bridge._
- **Are the 41 inferred relationships involving `hb_fonts()` (e.g. with `fit_name()` and `list_dir()`) actually correct?**
  _`hb_fonts()` has 41 INFERRED edges - model-reasoned connections that need verification._
- **Should `hb_detect.c` be split into smaller, more focused modules?**
  _Cohesion score 0.056329113924050635 - nodes in this community are weakly interconnected._