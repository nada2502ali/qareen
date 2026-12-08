// deps: (none)
// A cut at a byte count is only safe on a character boundary.
//
// Three sites measured a string one way and cut it another: the shared text fitter cut at any byte index, the
// artifact filename cut a stem at 16 bytes and wrote the result to the card, and the scope fields cut an
// operator's name to a width in bytes. This suite holds the rule they now share. Each case states what the
// pre-fix byte cut would have produced, so the failure is visible rather than described.
#include <stdio.h>
#include <string.h>
#include "hb_utf8.h"

static int passed, failed;

static void ck(size_t got, size_t want, const char *what)
{
    if (got == want) { passed++; return; }
    failed++;
    printf("FAIL %s (got %u want %u)\n", what, (unsigned)got, (unsigned)want);
}

/* Whether every byte in the first n belongs to a whole character: the property the length has to have, checked
 * without trusting the function that produced it. */
static int boundary_ok(const char *s, size_t n)
{
    size_t i = 0;
    while (i < n) {
        const unsigned char c = (unsigned char)s[i];
        size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (!len || i + len > n) return 0;
        i += len;
    }
    return 1;
}

int main(void)
{
    const char *ar = "\xd8\xaa\xd9\x82\xd8\xb1\xd9\x8a\xd8\xb1";   /* five two-byte characters */
    const char *eu = "\xe2\x82\xac";                                 /* one three-byte character */
    const char *em = "\xf0\x9f\x93\x81";                             /* one four-byte character */

    ck(hb_utf8_prefix("abcdef", 3), 3, "ascii cuts where it is asked");
    ck(hb_utf8_prefix("abcdef", 0), 0, "zero stays zero");
    ck(hb_utf8_prefix("abcdef", 6), 6, "a length past the end is the whole string");
    ck(hb_utf8_prefix("abcdef", 99), 6, "and so is a field width past the end");
    ck(hb_utf8_prefix("", 4), 0, "an empty string has nothing to keep");
    ck(hb_utf8_prefix(NULL, 4), 0, "no string, no prefix");

    /* The pre-fix cut for each of these was the number asked for: 1, 3, 2 - every one of them inside a
     * character. */
    ck(hb_utf8_prefix(ar, 1), 0, "one byte into a two-byte character keeps nothing");
    ck(hb_utf8_prefix(ar, 3), 2, "three bytes into two-byte characters keeps one");
    ck(hb_utf8_prefix(ar, 9), 8, "and an odd length backs off to the last whole one");
    ck(hb_utf8_prefix(eu, 2), 0, "two bytes of a three-byte character keeps nothing");
    ck(hb_utf8_prefix(eu, 3), 3, "the whole of it is kept");
    ck(hb_utf8_prefix(em, 3), 0, "three bytes of a four-byte character keeps nothing");
    ck(hb_utf8_prefix(em, 4), 4, "the whole of it is kept");
    ck(hb_utf8_prefix(em, 5), 4, "and a length past it keeps exactly it");

    /* A string that already ends inside a character - a field truncated somewhere else, which is how an
     * operator's name arrives from a token - comes back without the fragment, whatever length is asked for. */
    {
        char cut[12];
        memcpy(cut, ar, 9);
        cut[9] = 0;                       /* nine bytes of five two-byte characters: the tenth is missing */
        ck(hb_utf8_prefix(cut, sizeof cut), 8, "a string that ends inside a character loses the fragment");
        ck(hb_utf8_complete(cut), 8, "and complete length says where it really ends");
        ck(hb_utf8_complete(ar), strlen(ar), "a whole string is complete to its own length");
    }

    /* The property, over every length: whatever comes back is a whole number of characters. */
    int all = 1;
    for (size_t n = 0; n <= strlen(ar); n++) if (!boundary_ok(ar, hb_utf8_prefix(ar, n))) all = 0;
    for (size_t n = 0; n <= strlen(em); n++) if (!boundary_ok(em, hb_utf8_prefix(em, n))) all = 0;
    if (all) passed++; else { failed++; printf("FAIL some length left a fragment behind\n"); }

    printf("test_utf8: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
