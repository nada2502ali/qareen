#include "hb_fmt.h"

#include <stdbool.h>
#include <stdio.h>

void hb_fmt_dec(char *out, size_t n, float v, int decimals)
{
    if (!out || n == 0) return;
    if (decimals < 0) decimals = 0;
    if (decimals > 4) decimals = 4;
    const bool neg = v < 0.0f;
    float a = neg ? -v : v;
    long scale = 1;
    for (int i = 0; i < decimals; i++) scale *= 10;
    /* The scaling is done in double on purpose: in float, 99.95f * 10 rounds up to 999.5 and the tie rounds the
     * wrong way, while printf prints 99.9. The suite's tie sample is what found it. */
    long scaled = (long)((double)a * (double)scale + 0.5);
    long ip = scaled / scale;
    long fp = scaled % scale;
    if (decimals == 0) {
        snprintf(out, n, "%s%ld", neg ? "-" : "", ip);
    } else {
        snprintf(out, n, "%s%ld.%0*ld", neg ? "-" : "", ip, decimals, fp);
    }
}
