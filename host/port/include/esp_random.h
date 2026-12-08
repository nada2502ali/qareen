#pragma once
#include <stdint.h>
/* The device's hardware RNG. On the host there is none, so this is a fixed
 * sequence: the same bytes on every run, which is what lets a suite assert a
 * salt-derived path at all. It is not a source of randomness and nothing on the
 * device compiles it - host/port/include is on the host include path only. */
static inline uint32_t esp_random(void)
{
    static uint32_t x = 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}
