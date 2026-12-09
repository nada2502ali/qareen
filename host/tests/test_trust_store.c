// deps: ../../components/qareen/src/core/hb_crypto.c ../tests/stub_hal.c ../tests/stub_log.c
// defines: -DHB_KEY_STORE_ONLY
// libs: mbedcrypto
// Q408 closed: a build in which the trust store's key is the only key that can exist.
//
// The host build compiled a development key into the same list as the store's, so a suite that signed with the dev
// key and then verified proved the dev key worked - nothing about the store. This binary is built with
// HB_KEY_STORE_ONLY, which compiles the dev key out, so the two facts below are facts about the seam rather than
// about what happened to be in the binary:
//   1. with no store seam installed there is no key at all (the dev key is not there to fall back on);
//   2. with a store seam installed the list is exactly the store's key, and its id is the one the store named.
//
// What this does not prove: that a key provisioned by the station on a real card verifies on a board. That is a
// question for hardware, and it stays one.
#include <stdio.h>
#include <string.h>
#include "hb_crypto.h"

static int fails;
static int checks;

#define CHECK(cond, what) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s (line %d)\n", what, __LINE__); } } while (0)

static const char *STORE_PEM =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAE\n"
    "-----END PUBLIC KEY-----\n";

static bool s_have_store;
static uint32_t s_store_id;

static const char *store_source(uint32_t *key_id)
{
    if (!s_have_store) return NULL;
    if (key_id) *key_id = s_store_id;
    return STORE_PEM;
}

int main(void)
{
    const hb_pubkey_t *keys[8];

    /* 1. No store, no key. In a build with the development key compiled in this would be 1, and every later
     * assertion here would be about that key instead of the store. */
    s_have_store = false;
    size_t n = hb_crypto_keys(keys, 8);
    CHECK(n == 0, "a build with only the store and no store installed offers no key at all");

    /* 2. The store's key, and only the store's key. */
    hb_crypto_set_key_source(store_source);
    s_have_store = true;
    s_store_id = 7;
    n = hb_crypto_keys(keys, 8);
    CHECK(n == 1, "one key: the store's");
    CHECK(n == 1 && keys[0] && keys[0]->key_id == 7, "the key id is the one the store named");
    CHECK(n == 1 && keys[0] && keys[0]->pem && strcmp(keys[0]->pem, STORE_PEM) == 0,
          "the key material is the store's PEM");

    /* 3. A different id from the store is the answer, not a second key: the list is what the store says, not what
     * the build happens to carry. */
    s_store_id = 9;
    n = hb_crypto_keys(keys, 8);
    CHECK(n == 1 && keys[0]->key_id == 9, "the store's id follows the store, and the list is still one key");

    /* 4. A store that answers nothing is not a licence to offer the development key. */
    s_have_store = false;
    n = hb_crypto_keys(keys, 8);
    CHECK(n == 0, "an empty store leaves nothing to verify against");

    printf("test_trust_store: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
