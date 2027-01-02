#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "hb_types.h"

// The card, as this boot knows it, and the one destructive thing this product does to it.
//
// The state is read from the HAL rather than cached: a card is removable, and the answer that matters is the one at the
// moment of the question - a page drawn at boot said "mounted" for as long as the page lived, including after the card
// was pulled (the same shape as the mount-state defect Q88 closed at the boot line).
typedef enum {
    HB_CARD_UNKNOWN = 0,   // nobody has asked yet
    HB_CARD_PRESENT,       // mounted, contents kept, or blank and formatted
    HB_CARD_ABSENT,        // no partition, or not mounted
    HB_CARD_DAMAGED,       // refused rather than formatted: a damaged volume is not erased
} hb_card_state_t;

hb_card_state_t hb_card_state(void);
const char *hb_card_state_name(hb_card_state_t st);

/* Erase everything on the card, behind a yes. `yes` is the whole authorisation this function can check for itself: the
 * caller owns the authority (the console asks for presence, the page asks for the yes), and a function that erased a
 * card on a default argument would be one call away from a person losing every capture they had. Without the yes it
 * refuses and touches nothing - not even a listing. With it, every regular file under the storage root is removed, the
 * count is reported, and the record of it is the caller's to make through the gate: this function is the body, not the
 * decision. Directories are left in place, because the tree the device writes into is the device's own shape.
 *
 * A card that is not mounted is not an empty card: erasing nothing and answering HB_OK would let a person believe they
 * had wiped a card they never had. */
hb_result_t hb_card_erase(bool yes, unsigned *removed_out);
