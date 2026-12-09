#include "hb_hal.h"
#include <string.h>
#include "../src/core/hb_log.h"

static bool module_present(const char *id)
{
    hb_module_t m[12];
    size_t n = hb_hal_modules(m, 12);
    for (size_t i = 0; i < n; i++)
        if (strcmp(m[i].id, id) == 0) return true;
    return false;
}

bool hb_hal_nfc_present(void) { return module_present("nfc"); }

hb_result_t hb_hal_nfc_poll(char *uid_hex, size_t n)
{
    if (uid_hex && n) uid_hex[0] = 0;
    if (!hb_hal_nfc_present()) return HB_ERR_NO_HW;
    // Reader is detected over I2C; the ISO14443A polling loop still needs a
    // bench test against a real tag before it is exposed.
    HB_LOGW("nfc", "reader detected, tag polling not enabled in this build");
    /* Q576: not a failure of the poll - there is no poll. The caller can now say which of the two it is. */
    return HB_ERR_NOT_IMPL;
}
