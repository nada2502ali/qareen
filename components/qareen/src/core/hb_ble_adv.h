#pragma once
/* A6: what a BLE advertisement says, parsed once, in core, so the device and the host read the same bytes the same
 * way and the parser can be fed a hostile advertisement by a host test.
 *
 * The HAL used to parse the advertisement itself for the local name and drop everything else, so no page could tell
 * one advertiser from another beyond the name it chose to print. The tracker families are identified by three things
 * the name never carries: the manufacturer's company identifier, the 16-bit service UUIDs the advertisement declares,
 * and, for Apple's manufacturer data, the type octet that says which Apple service it is.
 *
 * An advertisement is attacker-controlled: any device in radio range writes these bytes, and the length octets in
 * them are whatever it says. Every field here is read under a bound that is checked against the length actually
 * received, and nothing is read past it. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* How many service UUIDs one advertisement contributes to the table. The four tracker families need one each; a
 * larger number would let one advertisement crowd the row it lands in. */
#define HB_BLE_ADV_SERVICES 4

typedef struct {
    char name[24];                              /* the local name, 0x08 or 0x09, empty when none */
    uint16_t company_id;                        /* the manufacturer identifier; valid when has_company */
    bool has_company;
    uint8_t apple_type;                         /* Apple's type octet, 0 when the data is not Apple's */
    uint16_t services[HB_BLE_ADV_SERVICES];     /* 16-bit service UUIDs, declared or in service data, in order */
    uint8_t n_services;
} hb_ble_adv_t;

/* Parse the AD structures of one advertisement into `out`, which is cleared first. A truncated element ends the
 * walk: the advertisement is what it is, and a parser that guessed at the rest would be inventing bytes. */
void hb_ble_adv_parse(const uint8_t *data, size_t len, hb_ble_adv_t *out);
