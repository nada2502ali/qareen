#include "hb_seal_key.h"

const char *hb_seal_key_result_name(hb_seal_key_result_t r)
{
    switch (r) {
    case HB_SEAL_KEY_OK: return "the sealing key was read";
    case HB_SEAL_KEY_UNPROVISIONED: return "no HMAC key block carries that purpose on this device";
    case HB_SEAL_KEY_READ_PROTECTED: return "the HMAC key block is read-protected on this device";
    case HB_SEAL_KEY_READ_FAILED: return "the HMAC key block could not be read";
    }
    return "unknown";
}

bool hb_seal_key_all_zero(const uint8_t *key, size_t len)
{
    if (!key || !len) return true;   /* nothing is not a key either */
    uint8_t acc = 0;
    for (size_t i = 0; i < len; i++) acc = (uint8_t)(acc | key[i]);
    return acc == 0;
}
