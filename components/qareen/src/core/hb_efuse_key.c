/* The device answer to hb_seal_key_read: the eFuse HMAC key, purpose 8.
 *
 * Reading is not burning. Nothing in this file writes an eFuse - no esp_efuse_write_key, no set_key_purpose, no
 * set_read_protect - and check_seal_key.py refuses the gate if one appears here, so the out-of-scope list is
 * enforced rather than remembered. That list is the owner's and lives outside this repository; the gate is what
 * holds this file to it. Provisioning stays parked (Q405).
 *
 * The refusals, in the order they are decided:
 *   - no key block carries ESP_EFUSE_KEY_PURPOSE_HMAC_UP: UNPROVISIONED;
 *   - the block is empty: UNPROVISIONED (an empty block is not a key);
 *   - esp_efuse_get_key_dis_read() says the block is read-protected: READ_PROTECTED, before the read is tried;
 *   - the read fails: READ_FAILED;
 *   - the read succeeds and every byte is zero: UNPROVISIONED, because a zero key that seals happily is the failure
 *     that looks exactly like success.
 */
#include "hb_seal_key.h"
#include <string.h>
#include "esp_efuse.h"

hb_seal_key_result_t hb_seal_key_read(uint32_t key_id, uint8_t out[HB_SEAL_KEY_BYTES])
{
    if (!out) return HB_SEAL_KEY_READ_FAILED;
    memset(out, 0, HB_SEAL_KEY_BYTES);
    if (key_id != HB_SEAL_KEY_ID) return HB_SEAL_KEY_UNPROVISIONED;   /* one key id today */

    esp_efuse_block_t block;
    if (!esp_efuse_find_purpose(ESP_EFUSE_KEY_PURPOSE_HMAC_UP, &block)) return HB_SEAL_KEY_UNPROVISIONED;
    if (esp_efuse_block_is_empty(block)) return HB_SEAL_KEY_UNPROVISIONED;
    if (esp_efuse_get_key_dis_read(block)) return HB_SEAL_KEY_READ_PROTECTED;

    if (esp_efuse_read_block(block, out, 0, HB_SEAL_KEY_BYTES * 8) != ESP_OK) {
        memset(out, 0, HB_SEAL_KEY_BYTES);
        return HB_SEAL_KEY_READ_FAILED;
    }
    if (hb_seal_key_all_zero(out, HB_SEAL_KEY_BYTES)) {
        memset(out, 0, HB_SEAL_KEY_BYTES);
        return HB_SEAL_KEY_UNPROVISIONED;
    }
    return HB_SEAL_KEY_OK;
}
