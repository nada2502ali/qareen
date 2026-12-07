#include <stdint.h>
#include <stddef.h>
#include "hb_rsn.h"
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0 || size > 512) return 0;
    static hb_rsn_info_t info;
    if (hb_rsn_parse(data, (int)size, &info)) {
        if (info.pairwise_count > 4 || info.akm_count > 8) __builtin_trap();
    }
    return 0;
}
