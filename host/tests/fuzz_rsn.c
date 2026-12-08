// Mutation fuzzing for the RSN element parser, built with the sanitizers on.
// The corpus is seeded from the shapes a real beacon carries plus the malformed
// cases that broke comparable parsers: a length field that promises more than it
// has, a count field with nothing behind it, and a truncated tail.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hb_rsn.h"

static const uint8_t SEED_PSK[] = {
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x04, 0x01, 0x00, 0x00, 0x0f, 0xac, 0x04,
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x02, 0x00, 0x00,
};
static const uint8_t SEED_PMF[] = {
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x04, 0x01, 0x00, 0x00, 0x0f, 0xac, 0x04,
    0x02, 0x00, 0x00, 0x0f, 0xac, 0x02, 0x00, 0x0f, 0xac, 0x08, 0xc0, 0x00,
};
static const uint8_t SEED_SAE[] = {
    0x01, 0x00, 0x00, 0x0f, 0xac, 0x04, 0x02, 0x00, 0x00, 0x0f, 0xac, 0x04,
    0x00, 0x0f, 0xac, 0x0c, 0x01, 0x00, 0x00, 0x0f, 0xac, 0x08, 0xc0, 0x00,
};

int main(int argc, char **argv)
{
    long iters = argc > 1 ? atol(argv[1]) : 200000;
    if (iters <= 0) { printf("usage: fuzz_rsn [iterations > 0]\n"); return 2; }
    const uint8_t *seeds[3] = { SEED_PSK, SEED_PMF, SEED_SAE };
    size_t lens[3] = { sizeof SEED_PSK, sizeof SEED_PMF, sizeof SEED_SAE };
    uint8_t buf[128];
    hb_rsn_info_t info;
    long parsed = 0, refused = 0;

    srand(1234);
    for (long i = 0; i < iters; i++) {
        size_t which = (size_t)(rand() % 3);
        size_t n = lens[which];
        memcpy(buf, seeds[which], n);
        int edits = 1 + rand() % 4;
        for (int e = 0; e < edits; e++) {
            int op = rand() % 3;
            if (op == 0 && n > 0) buf[rand() % n] = (uint8_t)rand();
            else if (op == 1) n = (size_t)(rand() % (int)n + 1);       // truncate
            else if (n < sizeof buf) buf[n++] = (uint8_t)rand();       // extend
        }
        if (hb_rsn_parse(buf, (int)n, &info)) {
            parsed++;
            // Invariants the parser promises, checked on every accepted element.
            if (info.transition != (info.sae && info.psk) ||
                (info.pmf_required && !info.pmf_capable) ||
                ((info.sae && !info.psk) || info.owe) !=
                    (info.pmf_required && ((info.sae && !info.psk) || info.owe)) ||
                info.pairwise_count == 0 || info.akm_count == 0) {
                printf("FAIL invariant at iteration %ld (pc=%u ac=%u)\n", i,
                       (unsigned)info.pairwise_count, (unsigned)info.akm_count);
                return 1;
            }
        } else {
            refused++;
        }
    }
    printf("%ld iterations: %ld parsed, %ld refused, no sanitizer report\n", iters, parsed, refused);
    return 0;
}
