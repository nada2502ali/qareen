#pragma once
#include <stdbool.h>

/* Q271: does this shed step change the item? A step whose item already has the state the step would set changes
 * nothing, and recording it as a change hands the item to the next pass's restore, which un-hides what the
 * refresh hid. Pure and free of the toolkit so host/tests/test_strip_fit.c holds the cases without a display. */
static inline bool hb_strip_step_changes(bool compact, bool already_hidden, bool already_compact)
{
    return compact ? !already_compact : !already_hidden;
}

/* Q282: a step whose item is missing is a bar built wrong, and the fit meets it on every pass. Saying it once
 * per step keeps a broken bar from filling the ring with the same line, and the mask is what a gate reads to
 * know the bar is wrong at all. */
static inline bool hb_strip_first_report(unsigned *mask, unsigned bit)
{
    if (!mask || !bit) return false;
    if (*mask & bit) return false;
    *mask |= bit;
    return true;
}

static inline unsigned hb_strip_bits(unsigned mask)
{
    unsigned n = 0;
    for (; mask; mask &= mask - 1u) n++;
    return n;
}
