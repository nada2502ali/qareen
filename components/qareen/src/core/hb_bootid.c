/* Q199 face 2, and item 6: the value that is the same for the whole boot and different at the next one.
 *
 * It lived in hb_sys.c, whose other functions read the board, the power state and the heap, so nothing on the host could
 * link it without the whole HAL. A suite that asserts a log line carries the boot id has to read the same function the
 * device reads; stubbing the value it asserts would be a test of the stub. */
#include "hb_sys.h"
#include <stdbool.h>
#ifndef HB_HOST_BUILD
#include "esp_random.h"
#endif

/* esp_random() is seeded from the hardware RNG at start-up. A host run has no boots, so it returns 0 and the line prints
 * boot_id=0, which a reader can see is not an identity - a suite must assert the line carries the id this process reads,
 * not that the id looks like one. */
uint32_t hb_boot_id(void)
{
    static uint32_t s_id;
    static bool s_have;
    if (!s_have) {
#ifdef HB_HOST_BUILD
        s_id = 0;
#else
        s_id = esp_random();
#endif
        s_have = true;
    }
    return s_id;
}
