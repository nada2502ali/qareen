// Credential protection: sealed secret storage, never plaintext at rest.
// ChaCha20-Poly1305 (RFC 8439) under a caller-supplied 32-byte key from
// the trust chain. No key means fail closed: nothing is stored, nothing
// is returned. Entries expire (short retention), purge zeroizes, delete
// zeroizes. This module protects the device's own secrets (scope tokens,
// evidence material); capturing anyone else's credentials stays refused.
#ifndef HB_VAULT_H
#define HB_VAULT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

#define HB_VAULT_KEY_LEN 32
#define HB_VAULT_NONCE_LEN 12
#define HB_VAULT_TAG_LEN 16
#define HB_VAULT_MAX_SECRET 256
#define HB_VAULT_SLOTS 8
#define HB_VAULT_DEFAULT_RETENTION_MS (15u*60u*1000u) /* 15 minutes */

typedef struct {
    bool used;
    char id[24];
    uint64_t expires_ms;
    uint8_t nonce[HB_VAULT_NONCE_LEN];
    uint8_t tag[HB_VAULT_TAG_LEN];
    uint16_t len;
    uint8_t sealed[HB_VAULT_MAX_SECRET]; /* ciphertext only, never plaintext */
} hb_vault_entry_t;

typedef struct {
    bool keyed;
    uint8_t key[HB_VAULT_KEY_LEN];
    uint64_t nonce_ctr;
    hb_vault_entry_t slots[HB_VAULT_SLOTS];
} hb_vault_t;

/* key may be NULL: vault stays unkeyed and every operation fails closed. */
void hb_vault_init(hb_vault_t *v, const uint8_t key[HB_VAULT_KEY_LEN]);
/* Seal a secret under id with retention from now_ms. Overwrites same id
 * after zeroizing the old entry. */
hb_result_t hb_vault_put(hb_vault_t *v, const char *id, const uint8_t *secret,
                         size_t len, uint64_t now_ms, uint32_t retention_ms);
/* Open into out (caller zeroizes). Expired entries are purged, not returned. */
hb_result_t hb_vault_get(hb_vault_t *v, const char *id, uint8_t *out, size_t cap,
                         size_t *out_len, uint64_t now_ms);
bool hb_vault_delete(hb_vault_t *v, const char *id);       /* zeroizes */
size_t hb_vault_purge_expired(hb_vault_t *v, uint64_t now_ms); /* zeroizes */
void hb_vault_wipe(hb_vault_t *v);                          /* key + all entries */
void hb_vault_zeroize(void *p, size_t n);
#endif
