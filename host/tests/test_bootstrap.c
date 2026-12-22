// deps: ../../components/qareen/src/net/hb_netmgr.c ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_gate_record.c ../../components/qareen/src/core/hb_perm.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_ckpt.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_token.c ../tests/stub_hal.c ../tests/stub_sys_date.c ../tests/stub_sys_delay.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// N1: the bootstrap the product never tested.
//
// HB_PERM_NET_CONFIG is what HB_EFFECT_WIFI_AP asks for. Settings did not list the bit and the console could only
// revoke, so on every device that ever shipped the AP was refused for a permission nothing could grant - and no
// suite could see it, because every suite that touches the AP stubs the gate and every suite that touches the
// permission store stubs it too. This one links the real netmgr, the real radio, the real gate and the real store,
// and walks the bootstrap in the order a person does: a fresh device is refused for the permission, the grant lands,
// and the same call gets past the permission to the next thing the chain asks for.
//
// N1 continued: the middle of that walk was missing, and the reason is the interesting part. The first version of this
// suite could not reach the permission at all, because the gate asks for the scope before it asks for the permission -
// so every check stopped at the scope refusal, and the scope module was stubbed out to make that deterministic. The
// suite therefore asserted the one thing it had disabled the ability to test.
//
// The scope module is linked now. A token covering the AP is minted with the repository's test-only key, offered to
// the trust store the way the device learns a key, and installed through hb_scope_install_token - the real verifier,
// the real window, no stub answering yes. With that token and the capability not granted, the AP stops at
// REFUSED_PERM: the refusal that was invisible. With the grant it starts.
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hb_netmgr.h"
#include "hb_perm.h"
#include "hb_hal.h"
#include "hb_gate.h"
#include "hb_time.h"
#include "hb_scope.h"
#include "hb_boottrust.h"
#include "hb_event.h"
#include "hb_sys.h"
#include "hb_web.h"
#include "hb_token.h"
#include "hb_lock.h"
#include "hb_crypto.h"
#include "hb_trust.h"
#include "hb_config.h"

/* stub_hal.c brings the config store; the rest is what the real gate and netmgr call out to, stubbed to the
 * smallest thing that answers: no boot trust state, a clock that has synced, no web surface, and an event bus that
 * keeps nothing. The permission store and the scope are NOT stubbed - they are what the bootstrap walks, and a stub
 * for either of them is the defect this suite exists to catch. */
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn) { (void)why; (void)wn; return (hb_boot_state_t)0; }
const char *hb_boot_state_name(hb_boot_state_t s) { (void)s; return "ok"; }
/* The clock: a wall-window token is refused wherever the window cannot be evaluated, so this suite answers the way a
 * device that has synced does. The instant itself is stub_hal's fixed hb_time_unix, so the token's window and the
 * scope's re-check read the same number. */
hb_clock_t hb_time_clock(void) { return HB_CLOCK_SNTP; }
const char *hb_sys_time_str(void) { return "--:--"; }
/* The presence proof the console authority needs. Not this path: the AP is gated with a scope token. */
bool hb_lock_presence_proved(uint32_t window_ms) { (void)window_ms; return false; }
hb_result_t hb_web_start(void) { return HB_OK; }
void hb_web_stop(void) { }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }
void vTaskDelay(uint32_t t) { (void)t; }

/* The Wi-Fi driver below the HAL: this suite is about the gate in front of the radio, not about the driver, so
 * every call answers "configured" and keeps nothing. hb_radio.c is the real arbiter and the real gate is in front. */
hb_result_t hb_hal_wifi_ready(void) { return HB_OK; }
hb_result_t hb_hal_wifi_mac(bool ap, uint8_t out[6]) { (void)ap; memset(out, 0, 6); return HB_OK; }
hb_result_t hb_hal_wifi_ap_config(const char *s, const char *p, uint8_t ch, uint8_t max)
{
    (void)s; (void)p; (void)ch; (void)max;
    return HB_OK;
}
hb_result_t hb_hal_wifi_sta_config(const char *s, const char *p, const uint8_t b[6])
{
    (void)s; (void)p; (void)b;
    return HB_OK;
}

/* The token, minted here rather than by a helper the device also runs: the format is hb_token.h's, the signature is a
 * real ECDSA P-256 one over the header, and the key is the repository's test-only manifest key (named test-only in its
 * own filename and README, and carried by no device build). The offsets are the format's, and hb_token_verify is what
 * reads them back - if this suite and the format ever disagree, the install is refused and the check says so. */
#define KEY_ID 3u
/* The key below is the development key, byte for byte: its public half is HB_KEY_MANIFEST_DEV_PEM in
 * components/qareen/src/core/hb_keys.h, which the host build compiles in. That is why this suite is about the id and
 * not about the material - a signature from this key verifies in any host build, and what makes the store's key the
 * one that answers is KEY_ID, the id the store files it under, not the bytes. A reader who takes the fixture for a
 * second key would be reading a test of key selection as a test of key material. */
#define FIXTURE_KEY "../tests/fixtures/test-only-manifest-signing.key.pem"
#define FIXTURE_PUB "../tests/fixtures/test-only-manifest-signing.pub.pem"

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    const long n = ftell(f);
    if (n <= 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    char *buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); return NULL; }
    buf[n] = 0;
    fclose(f);
    return buf;
}

static void put16(uint8_t *b, size_t at, uint16_t v) { b[at] = (uint8_t)(v & 0xff); b[at + 1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, size_t at, uint32_t v) { for (int i = 0; i < 4; i++) b[at + i] = (uint8_t)((v >> (8 * i)) & 0xff); }
static void put64(uint8_t *b, size_t at, long long v) { for (int i = 0; i < 8; i++) b[at + i] = (uint8_t)(((unsigned long long)v >> (8 * i)) & 0xff); }

/* One token that names the AP and nothing else, so the gate's answer cannot come from a bit that covers more than the
 * action asked for. Returns its length, or 0 when the signature could not be made. */
static size_t mint_ap_token(uint8_t *b, const char *priv_pem, size_t *sig_len, int64_t now)
{
    memset(b, 0, HB_TOKEN_MAX_LEN);
    memcpy(b, HB_TOKEN_MAGIC, 4);
    b[4] = HB_TOKEN_VERSION;
    b[5] = 0;
    put16(b, 6, HB_TOKEN_BODY_LEN);
    put64(b, 8, 4242);
    snprintf((char *)b + 16, 24, "%s", "operator");
    snprintf((char *)b + 40, 24, "%s", "lab");
    snprintf((char *)b + 64, 20, "%s", "192.168.1.0/24");
    snprintf((char *)b + 84, 16, "%s", "ASM-0001");
    put32(b, 100, 1u << HB_EFFECT_WIFI_AP);
    put64(b, 104, (long long)now - 60);
    put64(b, 112, (long long)now + 600);
    put32(b, 120, 0);
    put32(b, 124, KEY_ID);
    *sig_len = HB_TOKEN_MAX_SIG;
    if (hb_crypto_sign(b, HB_TOKEN_HDR_LEN, priv_pem, b + HB_TOKEN_HDR_LEN + 2, sig_len) != HB_OK) return 0;
    put16(b, HB_TOKEN_HDR_LEN, (uint16_t)*sig_len);
    return HB_TOKEN_HDR_LEN + 2 + *sig_len;
}

/* The seam hb_trust.c sets: the verifier asks for the key this device holds. */
static const char *s_pub_pem;
static const char *test_key_source(uint32_t *key_id)
{
    *key_id = KEY_ID;
    return s_pub_pem;
}

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

int main(void)
{
    int checks = 0;

    /* The boot secrets the AP refuses without: this is a device that has them and has granted nothing. */
    hb_config_set_str("ap_token", "bootstrap-test-secret");
    hb_config_set_str("ap_pass", "bootstrap-test-secret");
    hb_perm_init();
    hb_netmgr_init();

    checks++;
    CHECK(!hb_perm_check(HB_PERM_NET_CONFIG), "a fresh device has not granted the network config");

    /* The first thing a person meets is the scope, not the permission: the gate asks for the token before it asks
     * whether the capability is granted. That ordering is why the unreachable bit was invisible - every test of "the
     * AP is refused" stopped at the scope refusal and never reached the permission behind it. */
    checks++;
    const hb_result_t first = hb_netmgr_ap_start();
    CHECK(first == HB_ERR_PERM && hb_hal_radio_refusal_decision() == HB_GATE_REFUSED_SCOPE,
          "the AP on a device with no token is refused for the scope, and the gate's decision says so");

    /* The grant, by the name the console takes, through the real store. */
    uint32_t bit = 0;
    checks++;
    CHECK(hb_perm_from_name("net-config", &bit) && hb_perm_grant(bit) == HB_OK,
          "the console's grant command reaches the store");
    checks++;
    CHECK(hb_perm_check(HB_PERM_NET_CONFIG), "the bit the AP asks for is granted");

    /* And the grant does not change the first refusal, because the scope is still what is missing: the two
     * refusals are separate, and the page now prints which one happened. */
    checks++;
    const hb_result_t second = hb_netmgr_ap_start();
    CHECK(second == HB_ERR_PERM && hb_hal_radio_refusal_decision() == HB_GATE_REFUSED_SCOPE,
          "with the bit granted the AP still stops at the scope, and says so rather than naming a permission");

    /* ---- the middle of the bootstrap: a token, then the permission, then the AP ---- */

    /* The capability comes back out of the store first, because the middle step needs it ungranted. This is also the
     * other half of N1: the store can take a bit back, and the gate reads the store rather than a copy of it. */
    checks++;
    CHECK(hb_perm_revoke(bit) == HB_OK && !hb_perm_check(HB_PERM_NET_CONFIG),
          "the console's revoke reaches the store, and the bit is ungranted again");

    /* The key the token is signed with. The device's verifier asks this source for the key it holds - the same seam
     * hb_trust.c sets once it has provisioned one - so the signature below is checked against a real public key with
     * mbedtls doing the arithmetic, and nothing here answers "verified" on its own. Provisioning trust is hb_trust's
     * own suite; this one needs a device that holds a key, and says so rather than pretending to provision one. */
    char *priv_pem = slurp(FIXTURE_KEY), *pub_pem = slurp(FIXTURE_PUB);
    checks++;
    CHECK(priv_pem && pub_pem, "the test-only signing key is readable");
    s_pub_pem = pub_pem;
    hb_crypto_set_key_source(test_key_source);
    {
        const hb_pubkey_t *keys[4];
        checks++;
        CHECK(pub_pem && hb_crypto_keys(keys, 4) >= 1 && keys[0] && keys[0]->key_id == KEY_ID,
              "and the verifier is given that key");
    }

    uint8_t blob[HB_TOKEN_MAX_LEN];
    size_t siglen = 0;
    const size_t tok_len = priv_pem ? mint_ap_token(blob, priv_pem, &siglen, hb_time_unix()) : 0;
    checks++;
    CHECK(tok_len > HB_TOKEN_HDR_LEN + 2 && siglen > 8, "a token covering the AP was minted and signed");
    checks++;
    CHECK(tok_len && hb_scope_install_token(blob, tok_len) == HB_OK && hb_scope_confirmed(),
          "the device verifies it and the scope is confirmed");
    checks++;
    CHECK((hb_scope_token_effects() & (1u << HB_EFFECT_WIFI_AP)) != 0,
          "and the scope carries the effect the AP asks for");

    /* The refusal that nothing could reach before this: a token that covers the action, and the capability not
     * granted. It is the middle of the bootstrap, and it is the one the operator's page has to be able to name. */
    checks++;
    const hb_result_t with_token = hb_netmgr_ap_start();
    CHECK(with_token == HB_ERR_PERM && hb_hal_radio_refusal_decision() == HB_GATE_REFUSED_PERM,
          "with a valid token and no grant the AP is refused for the permission, and the gate says so");

    /* And the grant closes the bootstrap. */
    checks++;
    CHECK(hb_perm_grant(bit) == HB_OK, "the grant lands a second time");
    checks++;
    const hb_result_t closed = hb_netmgr_ap_start();
    CHECK(closed == HB_OK && hb_netmgr_ap_running(),
          "with the token and the grant the AP starts, which is the whole of the bootstrap");

    free(priv_pem);
    free(pub_pem);

    printf("test_bootstrap: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
