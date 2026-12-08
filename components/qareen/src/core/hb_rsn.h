#pragma once
#include <stdint.h>
#include <stdbool.h>

// What the RSN element of a beacon tells us about management frame protection
// and the authentication kind. Kept in its own file, with no dependencies, so
// it can be tested against fixed vectors instead of only against whatever the
// air happens to carry.
//
// Suite types are read only under the standard 00-0F-AC OUI. A vendor suite
// whose last byte happens to be 8 is not SAE, and a vendor AKM is not silently
// promoted to PSK or enterprise: unknown stays unknown to the classifier.
typedef struct {
    bool pmf_capable;    // MFPC: the BSS can do PMF
    bool pmf_required;   // MFPR: the BSS requires PMF, so forged deauths are dropped
    bool sae;            // an AKM suite of type 8 or 9 (SAE / FT-SAE)
    bool psk;            // a PSK-family AKM suite
    bool enterprise;     // an 802.1X-family AKM suite
    bool owe;            // Opportunistic Wireless Encryption AKM suite
    bool transition;     // SAE and PSK both advertised: WPA3 transition mode
    bool wep;            // a WEP group or pairwise cipher suite
    uint8_t pairwise_count;
    uint8_t akm_count;
} hb_rsn_info_t;

// Parses the body of an RSN information element (the bytes after the id and
// length). Every read is bounds checked against len; a malformed element
// returns false and leaves nothing half-parsed behind.
bool hb_rsn_parse(const uint8_t *ie, int len, hb_rsn_info_t *out);
