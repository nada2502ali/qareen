// What this board can actually do, and which apps that leaves.
//
// The menu is built from what the board proves it has (D78): the active profile
// carries the device mask the boot probe confirmed, and an app whose hardware
// is absent is not drawn at all. A greyed tile is a promise the board cannot
// keep.

#ifndef HB_CAPS_H
#define HB_CAPS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *board;
    uint32_t devices;      // HB_DEV_* bits the board actually has
    uint16_t width, height;
} hb_caps_t;

const hb_caps_t *hb_caps_active(void);
bool hb_caps_has(uint32_t dev);
bool hb_caps_app_available(const char *app_id);
size_t hb_caps_hidden_count(void);        // apps this board does not get, for the note

#endif
