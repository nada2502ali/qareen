#include "hb_hal.h"
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include "esp_vfs_fat.h"
#include "ff.h"
#include "esp_partition.h"
#include "../src/core/hb_log.h"

static bool s_mounted;
static hb_storage_state_t s_state = HB_STORAGE_ABSENT;
static const char *ROOT = "/storage";
static wl_handle_t s_wl;

const char *hb_hal_storage_root(void) { return ROOT; }
hb_storage_state_t hb_hal_storage_state(void) { return s_state; }

const char *hb_storage_state_name(hb_storage_state_t st)
{
    switch (st) {
    case HB_STORAGE_MOUNTED:   return "mounted";
    case HB_STORAGE_FORMATTED: return "formatted (was blank)";
    case HB_STORAGE_DAMAGED:   return "damaged, not formatted";
    default:                   return "unavailable";
    }
}

/* Is the FAT partition untouched? An unformatted or factory-blank volume reads as
 * all 0xFF. Anything else has a filesystem on it - possibly a damaged one - and a
 * damaged filesystem is exactly what must not be erased. */
static bool partition_is_blank(void)
{
    const esp_partition_t *pt = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                                         ESP_PARTITION_SUBTYPE_DATA_FAT, "storage");
    if (!pt) return false;
    uint8_t sec[32];
    if (esp_partition_read(pt, 0, sec, sizeof sec) != ESP_OK) return false;
    for (size_t i = 0; i < sizeof sec; i++)
        if (sec[i] != 0xFF) return false;
    return true;
}
bool hb_hal_storage_mounted(void) { return s_mounted; }

hb_result_t hb_hal_storage_mount(void)
{
    if (s_mounted) return HB_OK;
    /* First attempt: never format. A volume with a filesystem on it is mounted or
     * refused; the old code answered any failure by formatting, which is how an
     * evidence trail disappears without a line in the log. */
    esp_vfs_fat_mount_config_t cfg = {
        .format_if_mount_failed = false,
        .max_files = 8,
        .allocation_unit_size = 4096,
    };
    esp_err_t e = esp_vfs_fat_spiflash_mount_rw_wl(ROOT, "storage", &cfg, &s_wl);
    if (e != ESP_OK && hb_storage_may_format(partition_is_blank())) {
        /* A blank volume is the one case where formatting loses nothing, and it is
         * what makes a freshly flashed device work at all. */
        cfg.format_if_mount_failed = true;
        HB_LOGW("storage", "volume is blank; formatting it");
        e = esp_vfs_fat_spiflash_mount_rw_wl(ROOT, "storage", &cfg, &s_wl);
        if (e == ESP_OK) {
            s_state = HB_STORAGE_FORMATTED;
            HB_LOGW("storage", "formatted a blank volume at %s", ROOT);
        }
    }
    if (e != ESP_OK) {
        s_state = HB_STORAGE_DAMAGED;
        HB_LOGE("storage", "mount refused, volume left as it is: %s", esp_err_to_name(e));
        return HB_ERR;
    }
    /* a closed finding: these three were unchecked. A card with no room, or a volume that came back read-only, leaves the
     * mount up and the directory missing - and the first of them is where the log file lives, so the failure
     * surfaced as a log that silently wrote nothing. Name the directory here, at the one place that tries. */
    static const char *const dirs[] = { "/storage/logs", "/storage/cases", "/storage/exports" };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        if (mkdir(dirs[i], 0777) != 0 && errno != EEXIST) {
            HB_LOGW("storage", "could not create %s: errno %d", dirs[i], errno);
        }
    }
    s_mounted = true;
    if (s_state != HB_STORAGE_FORMATTED) s_state = HB_STORAGE_MOUNTED;
    if (s_state == HB_STORAGE_MOUNTED) HB_LOGI("storage", "mounted at %s", ROOT);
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

bool hb_hal_storage_alias(const char *dir, const char *name, char *out, size_t n)
{
    /* The volume the VFS mounted is the first FatFs drive, so its paths start at "0:". The lookup is best
     * effort on purpose: a volume that answers differently, an exFAT card that keeps no short names, or a
     * directory that will not open all return false, and the page falls back to numbering the rows it hid
     * rather than showing nothing. */
    if (!s_mounted || !dir || !name || !out || n < 13) return false;
    const size_t rl = strlen(ROOT);
    const char *rel = (!strncmp(dir, ROOT, rl)) ? dir + rl : dir;
    char fpath[320];
    const int w = snprintf(fpath, sizeof fpath, "0:%s", rel[0] ? rel : "/");
    if (w < 0 || w >= (int)sizeof fpath) return false;
    FF_DIR d;
    if (f_opendir(&d, fpath) != FR_OK) return false;
    FILINFO fi;
    bool found = false;
    for (;;) {
        if (f_readdir(&d, &fi) != FR_OK || fi.fname[0] == 0) break;
        if (!strcmp(fi.fname, name)) {
            if (fi.altname[0]) { snprintf(out, n, "%s", fi.altname); found = true; }
            break;
        }
    }
    f_closedir(&d);
    return found;
}
