#include "hb_scope.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "esp_timer.h"
#include "hb_log.h"
#include "hb_event.h"

static uint32_t bswap32(uint32_t v)
{
    return ((v & 0x000000FFu) << 24) | ((v & 0x0000FF00u) << 8) |
           ((v & 0x00FF0000u) >> 8) | ((v & 0xFF000000u) >> 24);
}

static hb_scope_t s_scope;
static uint32_t s_denied;
static uint32_t s_seq;

void hb_scope_init(void) { memset(&s_scope, 0, sizeof(s_scope)); s_denied = 0; s_seq = 0; }

hb_result_t hb_scope_parse_cidr(const char *cidr, uint32_t *net_be, uint32_t *mask_be)
{
    if (!cidr || !net_be || !mask_be) return HB_ERR_ARG;
    char buf[20];
    snprintf(buf, sizeof(buf), "%s", cidr);
    char *slash = strchr(buf, '/');
    int bits = 32;
    if (slash) { *slash = 0; bits = atoi(slash + 1); if (bits < 0 || bits > 32) return HB_ERR_ARG; }
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (sscanf(buf, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) return HB_ERR_ARG;
    if (a > 255 || b > 255 || c > 255 || d > 255) return HB_ERR_ARG;
    uint32_t host = (a << 24) | (b << 16) | (c << 8) | d;
    uint32_t mask = bits == 0 ? 0u : (0xFFFFFFFFu << (32 - bits));
    *net_be = bswap32(host) & bswap32(mask);
    *mask_be = bswap32(mask);
    return HB_OK;
}

hb_result_t hb_scope_begin(const char *name, const char *cidr, uint32_t minutes)
{
    uint32_t net, mask;
    if (hb_scope_parse_cidr(cidr, &net, &mask) != HB_OK) return HB_ERR_ARG;
    if (mask == 0) return HB_ERR_ARG;   // a /0 is never an authorised scope
    memset(&s_scope, 0, sizeof(s_scope));
    snprintf(s_scope.id, sizeof(s_scope.id), "ASM-%04u", (unsigned)(++s_seq));
    snprintf(s_scope.name, sizeof(s_scope.name), "%s", name ? name : "assessment");
    snprintf(s_scope.cidr, sizeof(s_scope.cidr), "%s", cidr);
    s_scope.net_be = net;
    s_scope.mask_be = mask;
    s_scope.started_ms = (uint64_t)(esp_timer_get_time() / 1000);
    s_scope.expires_ms = s_scope.started_ms + (uint64_t)minutes * 60000ull;
    s_scope.active = true;
    s_scope.confirmed = false;
    HB_LOGI("scope", "%s created, target %s, %u min, awaiting confirmation", s_scope.id, cidr, (unsigned)minutes);
    hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 1, 0);
    return HB_OK;
}

hb_result_t hb_scope_confirm(void)
{
    if (!s_scope.active) return HB_ERR_STATE;
    s_scope.confirmed = true;
    HB_LOGW("scope", "%s CONFIRMED by operator: %s", s_scope.id, s_scope.cidr);
    hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 2, 0);
    return HB_OK;
}

void hb_scope_end(void)
{
    if (!s_scope.active) return;
    HB_LOGI("scope", "%s closed", s_scope.id);
    s_scope.active = false;
    s_scope.confirmed = false;
    hb_event_publish_simple(HB_EV_SCOPE_CHANGED, 0, 0);
}

bool hb_scope_active(void)
{
    if (!s_scope.active) return false;
    uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);
    if (now > s_scope.expires_ms) { HB_LOGW("scope", "%s expired", s_scope.id); s_scope.active = false; return false; }
    return true;
}

bool hb_scope_confirmed(void) { return hb_scope_active() && s_scope.confirmed; }

bool hb_scope_allows(uint32_t ip_be)
{
    if (!hb_scope_confirmed()) return false;
    if ((ip_be & s_scope.mask_be) != s_scope.net_be) { s_denied++; return false; }
    return true;
}

uint32_t hb_scope_denied(void) { return s_denied; }
const hb_scope_t *hb_scope_current(void) { return &s_scope; }
