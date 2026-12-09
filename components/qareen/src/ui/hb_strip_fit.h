#pragma once
#include <stdbool.h>

/* a closed finding: does this shed step change the item? A step whose item already has the state the step would set changes
 * nothing, and recording it as a change hands the item to the next pass's restore, which un-hides what the
 * refresh hid. Pure and free of the toolkit so host/tests/test_strip_fit.c holds the cases without a display. */
typedef enum {
    HB_STRIP_DO_NONE = 0,   /* nothing to change: the item already has the state this step would set */
    HB_STRIP_DO_HIDE,
    HB_STRIP_DO_COMPACT,
    HB_STRIP_DO_UNCOMPACT,  /* hidden by state and still carrying a compact from an earlier pass */
} hb_strip_action_t;

/* a closed finding: what a shed step should do, which is more than "change or not".
 *
 * The first version of this fix only asked whether the item was already compacted, so the compact step still ran on
 * an item the state had hidden: the owner mark on a bar with no radio held was compacted, its bit went into the mask,
 * and the next pass's restore cleared HIDDEN on it. Measured on cardputer at squeeze 156 and 160 - the mask full with
 * the owner hidden - and the final full-width refit printed the owner label visible on a bar with nothing to say.
 *
 * A hidden item frees no width, so shedding it can never help the bar fit, and the loop's job is to free width until
 * the clusters clear. So it is skipped. A compact it still carries is undone rather than left, because that compact
 * width would draw the moment the state unhides it - and undone without entering the mask, since the restore's only
 * job is to undo what this pass did. */
static inline hb_strip_action_t hb_strip_step_action(bool compact, bool already_hidden, bool already_compact)
{
    if (already_hidden) return already_compact ? HB_STRIP_DO_UNCOMPACT : HB_STRIP_DO_NONE;
    if (compact) return already_compact ? HB_STRIP_DO_NONE : HB_STRIP_DO_COMPACT;
    return HB_STRIP_DO_HIDE;
}

/* Q282 closed: a step whose item is missing is a bar built wrong, and the fit meets it on every pass. Saying it once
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
