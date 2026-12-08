/* The console waits through the platform now (hb_sys_delay_ms), so a suite that links hb_console.c
 * needs a definition of it. Linking the real hb_sys.c would drag the whole board and time layer into a
 * suite about the console's gate, so this is the one function, and it does nothing: the host has no
 * frames to miss. */
#include <stdint.h>

void hb_sys_delay_ms(uint32_t ms)
{
    (void)ms;
}
