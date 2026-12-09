#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "hb_types.h"
#include "hb_config.h"
#include "hb_event.h"
#include "hb_log.h"
#include "hb_bootline.h"
#include "hb_perm.h"
#include "hb_lock.h"
#include "hb_scope.h"
#include "hb_evidence.h"
#include "hb_app.h"
#include "hb_hal.h"
#include "hb_sys.h"
#include "hb_display.h"
#include "hb_ui.h"
#include "hb_console.h"
#include "hb_netmgr.h"
#include "hb_apps.h"
#include "hb_boottrust.h"
#include "hb_bootfault.h"
#include "hb_trust.h"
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

    /* Q407: a blind window left open when the device went down is closed here, before any
     * feature runs, and marked as closed at boot rather than measured - the device was not
     * running to see the end, and a window that claims a duration it did not watch is a
     * fabricated measurement on a page about coverage. */
    hb_hal_radio_blind_boot_close(0);
    /* C01: what this device trusts is decided once, here, before anything can offer it a token.
     * The state is read from the store and the chain, and the verifiers get their key from it. */
    hb_trust_init();
    hb_apps_register_all();
    /* Item 6: the line carries the image and the boot as well as the board, through the one function the suite reads
     * back, so a report is attributed by the line itself and not by a copy of its format string. */
    hb_boot_line_log(hb_hal_board()->device_id, hb_hal_board()->profile, (unsigned)hb_app_count());
}

void qareen_start(void)
{
    hb_log_init();
    /* Q384 closed: this result was discarded, so a device whose settings store would not open booted with no console
     * PIN, no grants, no case identity and no record count, and said so nowhere. The note is read by the boot
     * screen's READY line. */
    const hb_result_t cfg = hb_config_init();
    if (cfg != HB_OK) {
        hb_boot_fault_note("the settings store",
                           "the console PIN, the grants, the case identity and the record count", cfg);
        /* Q393: the row is 158 px on a 170 px board. This is what fits; the sentence above is the log's. */
        hb_boot_fault_headline("SETTINGS LOST");
        HB_LOGE("boot", "%s (%s)", hb_boot_fault(), hb_result_name(hb_boot_fault_result()));
    }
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
    /* The evidence module had no entry point: this list ran twelve inits and not this one, so the chain was never
     * loaded at boot and no case was ever opened. Records were written into a case named by a static default whose
     * directory nothing created, and the caller was told "failed" with no sentence about a case. It reads the open
     * case out of the settings store and the chain off the card, so it belongs after both - after hb_config_init()
     * for the case identity and after boot_sequence() for the card. */
    const hb_result_t ev = hb_evidence_init();
    if (ev != HB_OK) {
        hb_boot_fault_note("the evidence store", "the chain head and the open case", ev);
        hb_boot_fault_headline("EVIDENCE OFF");
        HB_LOGE("boot", "%s (%s)", hb_boot_fault(), hb_result_name(hb_boot_fault_result()));
    }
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
        hb_sys_delay_ms(8);
    }
}
