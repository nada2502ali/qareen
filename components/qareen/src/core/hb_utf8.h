#ifndef HB_UTF8_H
#define HB_UTF8_H
#include <stddef.h>
#include <string.h>

/* The largest length not greater than `n` that ends on a character boundary: a cut at that length cannot leave
 * a fragment of a character behind. A string measured one way and cut another is the defect this exists for -
 * a width in pixels and a length in bytes agree only while every character is one byte, and the day a name is
 * not ASCII they stop agreeing silently, leaving a label no font can draw or a filename no other tool can read.
 *
 * `n` at or past the string's own length returns that length, so a caller may pass a field width without
 * checking first. It lives in the header because it is six lines and every caller already links its own way:
 * a translation unit here would put a link dependency on the suites that compile a scope or an evidence
 * writer, and a deps line is a hand-written list that goes stale. */
static inline size_t hb_utf8_prefix(const char *s, size_t n)
{
    if (!s) return 0;
    const size_t len = strlen(s);
    if (n >= len) return len;
    /* s[n] is the first byte the cut drops. A continuation byte there means the cut is inside a character, so
     * the length steps back until it is not. A lead byte (or ASCII) there means the cut is already clean. */
    while (n > 0 && ((unsigned char)s[n] & 0xC0u) == 0x80u) n--;
    return n;
}

#endif
