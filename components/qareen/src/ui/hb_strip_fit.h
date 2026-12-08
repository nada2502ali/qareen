#pragma once
#include <stdbool.h>

/* Q271: does this shed step change the item? A step whose item already has the state the step would set changes
 * nothing, and recording it as a change hands the item to the next pass's restore, which un-hides what the
 * refresh hid. Pure and free of the toolkit so host/tests/test_strip_fit.c holds the cases without a display. */
static inline bool hb_strip_step_changes(bool compact, bool already_hidden, bool already_compact)
{
    return compact ? !already_compact : !already_hidden;
}
