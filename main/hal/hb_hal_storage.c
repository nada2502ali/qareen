#include "hb_hal.h"
#include <stdio.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "esp_partition.h"
#include "hb_log.h"

static bool s_mounted;
static const char *ROOT = "/storage";
static wl_handle_t s_wl;

const char *hb_hal_storage_root(void) { return ROOT; }
bool hb_hal_storage_mounted(void) { return s_mounted; }

hb_result_t hb_hal_storage_mount(void)
{
    if (s_mounted) return HB_OK;
    const esp_vfs_fat_mount_config_t cfg = {
        .format_if_mount_failed = true,
        .max_files = 8,
        .allocation_unit_size = 4096,
    };
    esp_err_t e = esp_vfs_fat_spiflash_mount_rw_wl(ROOT, "storage", &cfg, &s_wl);
    if (e != ESP_OK) {
        HB_LOGE("storage", "mount failed: %s", esp_err_to_name(e));
        return HB_ERR;
    }
    mkdir("/storage/logs", 0777);
    mkdir("/storage/cases", 0777);
    mkdir("/storage/exports", 0777);
    s_mounted = true;
    HB_LOGI("storage", "mounted at %s", ROOT);
    return HB_OK;
}

hb_result_t hb_hal_storage_usage(uint32_t *used_kb, uint32_t *total_kb)
{
    if (!s_mounted || !used_kb || !total_kb) return HB_ERR_NO_HW;
    uint64_t total = 0, freeb = 0;
    if (esp_vfs_fat_info(ROOT, &total, &freeb) != ESP_OK) return HB_ERR;
    *total_kb = (uint32_t)(total / 1024);
    *used_kb = (uint32_t)((total - freeb) / 1024);
    return HB_OK;
}
