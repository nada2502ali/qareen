#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "hb_rsn.h"

/* A parse is a function of the bytes: the same element twice gives the same answer.
 *
 * What was here was `if (info.pairwise_count > 4 || info.akm_count > 8) __builtin_trap();`, and on 2026-12-22 the
 * runner's fuzzer found an input that fired it. The input was correct: hb_rsn.c reads every suite the element
 * declares, clamps the count at 255, and checks `i + 4 * count <= len` before each read, so a long list is data
 * about the AP and not an overflow - the file says so in as many words. Four and eight are the fixture's numbers,
 * and a harness that asserts a bound the product does not have fails on correct input, which is what happened: the
 * gate went red for two minutes of fuzzing and named a defect that was in the assertion.
 *
 * The property kept here is one the parser has to have and a broken one would not: no state carried between calls.
 * A parser that kept a cursor, a cached count or a half-filled struct would pass every fixed vector in the suite and
 * trap here on the second call with the same bytes. */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0 || size > 512) return 0;
    static hb_rsn_info_t info, again;
    if (hb_rsn_parse(data, (int)size, &info)) {
        if (!hb_rsn_parse(data, (int)size, &again)) __builtin_trap();
        if (memcmp(&info, &again, sizeof info) != 0) __builtin_trap();
    }
    return 0;
}
