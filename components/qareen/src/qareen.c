#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "hb_types.h"
#include "hb_config.h"
#include "hb_event.h"
#include "hb_log.h"
#include "hb_perm.h"
#include "hb_lock.h"
#include "hb_scope.h"
#include "hb_app.h"
#include "hb_hal.h"
#include "hb_sys.h"
#include "hb_display.h"
#include "hb_ui.h"
#include "hb_console.h"
#include "hb_netmgr.h"
#include "hb_apps.h"
#include "hb_boottrust.h"
#include "qareen.h"

static void boot_sequence(void)
{
    HB_LOGI("boot", "qareen starting");
    hb_hal_init();
    hb_hal_storage_mount();
    hb_sys_init();
    // The manifest is checked before anything that could act on it, and the
    // result is one of verified, absent or refused. Nothing here blocks the boot:
    // a device that will not start on a bad manifest is a brick with a
    // bootloader. The recovery screen that consumes this state is the next run.
    hb_boot_trust_check();
    hb_apps_register_all();
    HB_LOGI("boot", "board %s profile %s, %u applications",
            hb_hal_board()->device_id, hb_hal_board()->profile, (unsigned)hb_app_count());
}

void qareen_start(void)
{
    hb_log_init();
    hb_config_init();
    hb_event_init();
    hb_perm_init();
    hb_scope_init();

    /* The board bring-up owns the profile and the buses, and the display needs
     * both: the panel driver is chosen from the profile and draws over SPI2. The
     * display used to be initialised first, so the profile was still NULL, the
     * panel returned "no driver", and every board booted headless with a log line
     * that read like a missing driver rather than a missing call. */
    boot_sequence();
    hb_lock_init();
    const hb_result_t disp = hb_display_init();
    hb_netmgr_init();
    hb_console_start();
    if (disp == HB_OK) {
        hb_ui_init();
        hb_ui_boot();
    } else {
        /* No display, no UI: building widgets against a NULL screen is a crash on
         * a device that could still be useful over the console. */
        HB_LOGE("boot", "no display: console and apps only, no screen");
    }

    uint32_t last = 0;
    for (;;) {
        hb_display_tick();
        uint32_t now = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
        if (now - last > 1000) { hb_sys_tick(); last = now; }
        vTaskDelay(pdMS_TO_TICKS(8));
    }
}
