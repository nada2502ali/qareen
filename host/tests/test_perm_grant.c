// deps: ../../components/qareen/src/core/hb_perm.c
// N1: the permission the Wi-Fi join and the access point ask for could not be granted.
//
// HB_PERM_NET_CONFIG is what HB_EFFECT_WIFI_JOIN and HB_EFFECT_WIFI_AP require. screen_settings.c listed six bits
// without it and the console's only permission command was `perm revoke-all`, so the gate's own sentence - "grant it
// in Settings > Permissions" - named a row that did not exist and a console that could not do it. The bit defaulted
// off and nothing in the product could turn it on.
//
// This suite links the real hb_perm.c and measures the store: a fresh device grants nothing, the console's name
// resolves to the bit the join asks for, a typo does not, the grant lands and survives a re-read of the store, and
// revoke-all takes it away again. What it cannot see: the console's dispatch (check_console.py holds every write
// command to console_write) and the radio (the join's gate decision is the gate's own suite).
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hb_perm.h"
#include "hb_event.h"

/* The store, as a RAM map: hb_perm.c is the only thing under test here. */
static int32_t s_map;
static bool s_written;
static int s_writes;
/* "never written" and "written zero" are different states, and a stub that returns the caller's default for both
 * cannot answer hb_config_set_i32_proven's read-back: the first version of this stub did exactly that, and
 * hb_perm_revoke_all() returned early because the store appeared to have kept nothing. The function was right and the
 * harness was wrong, which is why the assertion below is back. */
int32_t hb_config_get_i32(const char *key, int32_t def) { (void)key; return s_written ? s_map : def; }
hb_result_t hb_config_set_i32(const char *key, int32_t val)
{
    (void)key;
    s_map = val;
    s_written = true;
    s_writes++;
    return HB_OK;
}
/* hb_perm_revoke_all() writes through the proven variant; both reach the same map here. */
hb_result_t hb_config_set_i32_proven(const char *key, int32_t val)
{
    (void)key;
    s_map = val;
    s_written = true;
    s_writes++;
    return HB_OK;
}
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b)
{
    (void)t; (void)a; (void)b;
    return HB_OK;
}
void hb_log_write(int level, const char *tag, const char *fmt, ...) { (void)level; (void)tag; (void)fmt; }

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

int main(void)
{
    int checks = 0;
    hb_perm_init();
    checks++;
    CHECK(!hb_perm_check(HB_PERM_NET_CONFIG), "a device that has granted nothing has not granted the network config");

    uint32_t bit = 0;
    checks++;
    CHECK(hb_perm_from_name("net-config", &bit) && bit == HB_PERM_NET_CONFIG,
          "'net-config' resolves to the bit the join and the access point ask for");
    checks++;
    CHECK(!hb_perm_from_name("net-conf", &bit), "a name the console does not have resolves to nothing");

    checks++;
    CHECK(hb_perm_grant(HB_PERM_NET_CONFIG) == HB_OK && hb_perm_check(HB_PERM_NET_CONFIG),
          "the grant lands and the bit the join needs is granted");

    checks++;
    CHECK(s_writes == 1, "the grant reached the store");

    hb_perm_init();   /* a second read of the store, as a reboot would do */
    checks++;
    CHECK(hb_perm_check(HB_PERM_NET_CONFIG), "the grant survives a re-read of the store");

    hb_perm_revoke_all();
    checks++;
    CHECK(!hb_perm_check(HB_PERM_NET_CONFIG), "revoke-all takes it away again");

    printf("test_perm_grant: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
