#include "hb_hal.h"
#include <stdio.h>
#include <string.h>
#include "hb_log.h"

static bool module_present(const char *id)
{
    hb_module_t m[12];
    size_t n = hb_hal_modules(m, 12);
    for (size_t i = 0; i < n; i++)
        if (strcmp(m[i].id, id) == 0) return true;
    return false;
}

bool hb_hal_subghz_present(void) { return module_present("rf"); }

hb_result_t hb_hal_subghz_status(char *out, size_t n)
{
    if (!out || n < 8) return HB_ERR_ARG;
    if (!hb_hal_subghz_present()) { snprintf(out, n, "no module"); return HB_ERR_NO_HW; }
    // Transmit is not compiled in at all: the RF path is receive-only by design.
    snprintf(out, n, "CC1101 ready, RX only");
    return HB_OK;
}
