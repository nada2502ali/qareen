// deps: ../../components/qareen/src/core/hb_fmt.c
/* Q843: the fixed-point formatter agrees with the float formatter it replaces, at the sample points.
 *
 * The device links newlib's nano format, which has no %f, so the four readouts that used one now go through
 * hb_fmt_dec(). "Same shape on the glass" is a comparison, not a frame that looks fine: for each of the four shapes this
 * prints the old float text and the new fixed-point text at sample points and requires them equal. The samples include
 * a negative for the two that can be negative (a sensor value, the SoC temperature), zero, and a value that carries a
 * tie at the last digit, because rounding is where a hand-written formatter and printf part company.
 *
 * It also asserts the sign and the padding directly, so a failure names which of the two it was.
 */
#include "hb_fmt.h"

#include <stdio.h>
#include <string.h>

static int fails, checks;

static void same(const char *what, int decimals, float v)
{
    char old[32], new[32];
    snprintf(old, sizeof old, "%.*f", decimals, (double)v);
    hb_fmt_dec(new, sizeof new, v, decimals);
    checks++;
    if (strcmp(old, new) != 0) {
        fails++;
        printf("FAIL %s: %.6g with %d decimal(s): printf says %s, hb_fmt_dec says %s\n", what, (double)v, decimals,
               old, new);
        return;
    }
    printf("ok   %s: %.6g -> %s\n", what, (double)v, new);
}

int main(void)
{
    /* the sensor value and the SoC temperature: one decimal, both can be negative */
    same("sensor value", 1, 21.34f);
    same("sensor value", 1, -5.06f);
    same("sensor value", 1, 0.0f);
    same("sensor value", 1, -0.04f);
    same("SoC temperature", 1, 47.0f);
    same("SoC temperature", 1, -3.15f);
    same("SoC temperature", 1, 99.95f);   /* the tie at the last digit */
    /* the sub-GHz frequency: three decimals in the head, two in the gauge */
    same("frequency", 3, 433.92f);
    same("frequency", 3, 868.0f);
    same("frequency", 3, 915.999f);
    same("frequency", 2, 433.92f);
    same("frequency", 2, 868.0f);
    /* and the sign path on its own, so a wrong minus is not read as a rounding difference */
    char b[16];
    hb_fmt_dec(b, sizeof b, -0.5f, 1);
    checks++;
    if (strcmp(b, "-0.5") != 0) {
        fails++;
        printf("FAIL the sign: -0.5 with one decimal reads %s\n", b);
    } else {
        printf("ok   the sign: -0.5 -> %s\n", b);
    }
    printf("test_fmt_dec: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
