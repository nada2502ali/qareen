#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "hb_proto.h"
int main(void) {
    size_t count = 0; const hb_proto_t *tab = hb_proto_table(&count);
    if (!tab || !count) { printf("no proto table\n"); return 1; }
    srand(20261207);
    long cases = 0, checked = 0, bad = 0, rejected = 0;
    for (int p = 0; p < (int)count; p++) {
        for (int bc = 1; bc <= 64; bc++) {
            for (int rep = 0; rep < 2000; rep++) {
                uint64_t bits = ((uint64_t)rand() << 33) ^ ((uint64_t)rand() << 11) ^ (uint64_t)rand();
                if (bc < 64) bits &= ((1ULL << bc) - 1);
                uint16_t pulses[600]; size_t n = 0;
                hb_result_t e = hb_proto_encode(&tab[p], bits, (uint8_t)bc, pulses, 600, &n);
                cases++;
                if (e != HB_OK) { rejected++; continue; }
                uint64_t out = 0; uint8_t obc = 0;
                hb_result_t d = hb_proto_decode(&tab[p], pulses, n, &out, &obc);
                checked++;
                if (d != HB_OK || out != bits || obc != (uint8_t)bc) {
                    if (bad < 5) printf("VIOLATION proto=%d bc=%d rep=%d: encode ok (n=%zu) decode=%d out=%llx obc=%u\n",
                                        p, bc, rep, n, (int)d, (unsigned long long)out, obc);
                    bad++;
                }
            }
        }
    }
    printf("cases=%ld encoded_ok=%ld rejected_by_encode=%ld violations=%ld\n", cases, checked, rejected, bad);
    return bad ? 1 : 0;
}
