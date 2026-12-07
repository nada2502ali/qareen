#include "hb_console.h"
#include "hb_sys.h"
#include "hb_claims.h"
#include "hb_lock.h"
#include "hb_time.h"
#include "hb_versions.h"
#include "hb_evidence.h"
#include "hb_boottrust.h"
#include "hb_netmgr.h"
#include "hb_web.h"
#include "hb_config.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart_vfs.h"
#include "driver/uart.h"
#include "esp_system.h"

static void help(void)
{
    printf("\nQareen console, fw %s\n", HB_FW_VERSION);
    printf("  help            this list\n");
    printf("  info            board, uptime, memory, clock\n");
    printf("  claims          the claim register as the screens use it\n");
    printf("  time            clock and its source\n");
    printf("  lock            lock state\n");
    printf("  lock set <pin>  set a 4-8 digit PIN\n");
    printf("  lock clear <pin> clear it, PIN required\n");
    printf("  case            evidence case\n");
    printf("  join <ssid> [pass]   join a network\n");
    printf("  ap on|off       management access point\n");
    printf("  xfer on|off     file transfer page (token still required)\n");
    printf("  reboot\n");
}

static void info(void)
{
    const hb_sys_state_t *st = hb_sys_state();
    printf("board      %s (%s)\n", st->board, st->profile);
    printf("device     %s\n", st->device_id);
    printf("firmware   %s  rules %s  parser %s\n", HB_FW_VERSION, HB_RULES_VERSION, HB_PARSER_VERSION);
    printf("uptime     %lu s\n", (unsigned long)st->uptime_s);
    printf("memory     %u%% used, %lu KB free internal, %lu KB low-water\n",
           (unsigned)st->ram_pct, (unsigned long)st->ram_free_kb, (unsigned long)st->heap_low_kb);
    printf("clock      %s (%s)\n", st->clock_set ? hb_sys_time_str() : "--", st->clock_src);
    printf("storage    %s\n", st->sd_ok ? "mounted" : "unavailable");
    printf("claims     %u proven, %u unproven, %u unverified, %u refused\n",
           (unsigned)hb_claim_count_state(HB_CAP_PROVEN), (unsigned)hb_claim_count_state(HB_CAP_UNPROVEN),
           (unsigned)hb_claim_count_state(HB_CAP_UNVERIFIED), (unsigned)hb_claim_count_state(HB_CAP_REFUSED));
}

static void claims(void)
{
    for (size_t i = 0; i < HB_CLAIM_COUNT; i++) {
        char axes[128];
        printf("  %s  %-18s %-12s %s\n", hb_claims[i].id, hb_claims[i].text,
               hb_cap_state_name(hb_claim_state(&hb_claims[i])),
               hb_claim_axes(&hb_claims[i], axes, sizeof axes));
    }
}

static void run(char *line)
{
    // Trim, then split on the first space: the rest of the line is the argument,
    // so a PIN is never interpreted as a format or a flag.
    while (*line == ' ') line++;
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' ')) line[--n] = 0;
    if (!n) return;
    char *arg = strchr(line, ' ');
    if (arg) { *arg = 0; arg++; while (*arg == ' ') arg++; }

    if (!strcmp(line, "help")) help();
    else if (!strcmp(line, "info")) info();
    else if (!strcmp(line, "claims")) claims();
    else if (!strcmp(line, "time")) {
        printf("clock source %s, unix %lld\n", hb_time_source_str(), (long long)hb_time_unix());
    } else if (!strcmp(line, "case")) {
        printf("case %s, %u artifacts\n", hb_evidence_case(), (unsigned)hb_evidence_count());
    } else if (!strcmp(line, "verify")) {
        char why[160];
        hb_result_t vr = hb_evidence_verify(why, sizeof why);
        printf("case %s: %s (%s)\n", hb_evidence_case(), vr == HB_OK ? "chain ok" : "CHAIN FAILED", why);
    } else if (!strcmp(line, "head")) {
        uint8_t head[HB_CHAIN_HASH_LEN];
        uint32_t n = 0;
        hb_evidence_chain_head(head, &n);
        printf("case %s: %u records, head ", hb_evidence_case(), (unsigned)n);
        for (int i = 0; i < 8; i++) printf("%02x", head[i]);
        printf("...\n");
    } else if (!strcmp(line, "manifest")) {
        char why[160];
        hb_boot_state_t st = hb_boot_trust_state(why, sizeof why);
        printf("manifest %s: %s\n", hb_boot_state_name(st), why);
    } else if (!strcmp(line, "lock")) {
        if (!arg || !arg[0]) {
            printf("lock %s, %u tries left, wait %lu s\n", hb_lock_is_set() ? "set" : "not set",
                   (unsigned)hb_lock_tries_left(), (unsigned long)hb_lock_wait_s());
        } else if (!strncmp(arg, "set ", 4)) {
            hb_result_t r = hb_lock_set(arg + 4);
            printf("%s\n", r == HB_OK ? "PIN set" : "refused: 4 to 8 digits");
        } else if (!strncmp(arg, "clear ", 6)) {
            if (!hb_lock_is_set()) printf("no PIN set\n");
            else if (!hb_lock_verify(arg + 6)) printf("wrong PIN\n");
            else { hb_lock_clear(); printf("PIN cleared\n"); }
        } else printf("usage: lock [set <pin> | clear <pin>]\n");
    } else if (!strcmp(line, "join")) {
        char *sp = arg ? strchr(arg, ' ') : NULL;
        if (sp) *sp++ = 0;
        hb_result_t r = hb_netmgr_join(arg, sp);
        printf("%s\n", r == HB_OK ? "joining" : "refused: ssid required");
    } else if (!strcmp(line, "ap")) {
        if (arg && !strcmp(arg, "on")) {
            if (hb_netmgr_ap_start() == HB_OK && hb_web_start() == HB_OK) {
                printf("ap up: %s, token %s\n", hb_netmgr_ap_ssid(), hb_netmgr_token());
            } else printf("ap failed\n");
        } else if (arg && !strcmp(arg, "off")) { hb_web_stop(); hb_netmgr_ap_stop(); printf("ap down\n"); }
        else printf("ap is %s; usage: ap on|off\n", hb_netmgr_ap_running() ? "up" : "down");
    } else if (!strcmp(line, "xfer")) {
        if (arg && !strcmp(arg, "on")) { hb_netmgr_set_xfer(true); printf("transfer on: token still required\n"); }
        else if (arg && !strcmp(arg, "off")) { hb_netmgr_set_xfer(false); printf("transfer off\n"); }
        else printf("transfer is %s; usage: xfer on|off\n", hb_netmgr_xfer_enabled() ? "on" : "off");
    } else if (!strcmp(line, "reboot")) {
        printf("rebooting\n");
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_restart();
    } else {
        printf("unknown command: %s (try help)\n", line);
    }
}

static void console_task(void *arg)
{
    (void)arg;
    char line[96];
    for (;;) {
        if (fgets(line, sizeof line, stdin)) run(line);
        else vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void hb_console_start(void)
{
    // The UART console needs its VFS driver for line input; without this fgets
    // returns immediately and the console spins.
    uart_vfs_dev_use_driver(UART_NUM_0);
    xTaskCreate(console_task, "console", 4096, NULL, 2, NULL);
}
