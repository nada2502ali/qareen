#include "hb_card.h"
#include "hb_hal.h"
#include "hb_log.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

hb_card_state_t hb_card_state(void)
{
    switch (hb_hal_storage_state()) {
    case HB_STORAGE_MOUNTED:
    case HB_STORAGE_FORMATTED:
        return HB_CARD_PRESENT;
    case HB_STORAGE_DAMAGED:
        return HB_CARD_DAMAGED;
    case HB_STORAGE_ABSENT:
    default:
        return HB_CARD_ABSENT;
    }
}

const char *hb_card_state_name(hb_card_state_t st)
{
    switch (st) {
    case HB_CARD_PRESENT:  return "present";
    case HB_CARD_ABSENT:   return "no card";
    case HB_CARD_DAMAGED:  return "damaged";
    case HB_CARD_UNKNOWN:
    default:               return "not asked";
    }
}

/* One directory level at a time, files only. The root the device writes is a small tree; a walker that follows
 * symlinks would let a card place a link to something outside itself, and this is the one function in the product that
 * deletes a person's files, so it does not follow anything. */
static unsigned erase_dir(const char *dir, unsigned *removed)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    unsigned left = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char path[256];
        if (snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path) { left++; continue; }
        /* d_type where the filesystem reports it, stat where it does not: ESP-IDF's headers do not declare lstat, so a
         * walker that wanted to tell a link from a file could not be compiled for the device at all - the host suite
         * was green on it and the device build caught it. A FAT card has no links; the host's scratch card can, and a
         * link is not ours to remove either way, so the answer is the same and it is reached with calls the device
         * has. */
        bool is_dir = false;
        if (e->d_type == DT_DIR) is_dir = true;
        else if (e->d_type == DT_UNKNOWN) {
            struct stat st;
            if (stat(path, &st) != 0) { left++; continue; }
            is_dir = S_ISDIR(st.st_mode);
        }
        if (is_dir) { left += erase_dir(path, removed); continue; }
        if (e->d_type == DT_LNK || e->d_type == DT_FIFO || e->d_type == DT_SOCK || e->d_type == DT_CHR ||
            e->d_type == DT_BLK) { left++; continue; }
        if (remove(path) == 0) (*removed)++;
        else left++;
    }
    closedir(d);
    return left;
}

hb_result_t hb_card_erase(bool yes, unsigned *removed_out)
{
    if (removed_out) *removed_out = 0;
    /* The yes is checked before anything else, including the state read: a call without it must not even learn whether
     * there is a card, because the answer to that question is how a caller finds out it was one argument away. */
    if (!yes) return HB_ERR_ARG;
    if (!hb_hal_storage_mounted()) return HB_ERR_NO_HW;
    unsigned removed = 0;
    const unsigned left = erase_dir(hb_hal_storage_root(), &removed);
    if (removed_out) *removed_out = removed;
    HB_LOGI("card", "erase: %u file(s) removed, %u left", removed, left);
    /* A file that would not go is not a wipe. The count says what happened and the result says whether the card is as
     * the person asked for it: a partial erase reported as HB_OK is the failure that looks like success. */
    return left ? HB_ERR : HB_OK;
}
