#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "hb_proto.h"
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 3 || size > 600) return 0;
    size_t count = 0; const hb_proto_t *tab = hb_proto_table(&count);
    if (!tab || count == 0) return 0;
    const hb_proto_t *p = &tab[data[0] % count];
    size_t n = (size - 1) / 2; if (n == 0) return 0;
    static uint16_t pulses[300];
    for (size_t i = 0; i < n; i++) pulses[i] = (uint16_t)(data[1 + 2*i] | (data[2 + 2*i] << 8));
    uint64_t bits = 0; uint8_t bc = 0;
    hb_result_t r = hb_proto_decode(p, pulses, n, &bits, &bc);
    if (r == HB_OK && bc > 64) __builtin_trap();
    if (r == HB_OK && bc > 0 && (bits >> bc) != 0) __builtin_trap();   /* bits above bit_count must be clear */
    return 0;
}
