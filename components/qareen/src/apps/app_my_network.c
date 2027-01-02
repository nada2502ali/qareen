/* A5 MY NETWORK: the app. It probes the network this device joined and draws what answered.
 *
 * The page's rules, from docs/DESIGN/my-network.md:
 *  - the coverage line is on every state, because it is true in all of them: IPv4 local segment only, the /24 around
 *    this device, and a device that never answers is not listed;
 *  - the count of what was asked and what answered is the first sentence, because "I asked 254 addresses and nobody
 *    answered" and "there is nothing here" are different facts and a list cannot tell them apart;
 *  - a port that answers is a fact, not a camera: the row says which port, and the vendor column says why it is empty
 *    in this build rather than showing "unknown" as if it were an answer - the vendor needs an ARP read, which this
 *    build does not have;
 *  - the probe is refused before a join, and the refusal is a gate decision with a record, not a silence.
 */
#include "hb_apps.h"
#include "hb_oui.h"
#include "hb_netmgr.h"
#include "hb_hal.h"
#include "hb_gate.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

#define MYNET_ROWS     6
#define MYNET_MAX      24
#define MYNET_PORTS_N  6
#define MYNET_ADDRS    254     /* the /24 around this device: 1..254, its own address skipped */

static const uint16_t PORTS[MYNET_PORTS_N] = { 554, 80, 443, 23, 22, 8080 };

typedef struct {
    uint8_t last;           /* the address's last octet */
    uint8_t open_mask;      /* which of PORTS answered */
} dev_t;

static lv_obj_t *s_page, *s_parent;
static lv_timer_t *s_poll;
static bool s_refused;
static char s_refusal[160];
static bool s_running, s_done;
static unsigned s_next;                 /* 1..254 */
static unsigned s_sent, s_answered;
static dev_t s_dev[MYNET_MAX];
static size_t s_ndev;
static char s_net[16];                  /* "192.168.1." - the prefix the page names */
static uint8_t s_own;                   /* this device's own last octet */
static hb_net_answer_t s_last = HB_NET_TIMEOUT;   /* what the last probe answered, in the page's words */

static void reset_scan(void)
{
    s_running = s_done = false;
    s_next = 1;
    s_sent = s_answered = 0;
    s_ndev = 0;
    s_own = 0;
    memset(s_dev, 0, sizeof s_dev);
}

/* The sweep's start, as a call the hook can return. The two refusals below are the page's state and not a start
 * failure - the page draws them in its own band - but the hook still returns this call's result rather than a
 * constant, so a start that could not begin has somewhere to say so instead of reading as running. */
static hb_result_t begin_sweep(void)
{
    reset_scan();
    s_refused = false;
    s_refusal[0] = '\0';
    s_net[0] = '\0';
    if (!hb_netmgr_joined()) {
        /* Refused before a join, and the refusal is the gate's: a probe with no target. The gate writes the decision
         * record; this call is what makes the refusal a fact in the chain rather than a silence on the page. */
        (void)hb_gate_check_target(HB_EFFECT_NET_PROBE, 0, HB_AUTH_SCOPE_TOKEN);
        /* Not a resource refusal: nothing is in use, and "close that application and start again" would send the
         * person to the wrong place. The page says it in its own band - DEGRADED, with the coverage line beside it -
         * because "not joined" is a fact about what this page can see, not about what it could not get. */
        s_refused = true;
        snprintf(s_refusal, sizeof s_refusal, "not joined to a network, so there is nothing to ask");
        return HB_OK;
    }
    {
        const char *ip = hb_netmgr_ip();
        unsigned a = 0, b = 0, c = 0, d = 0;
        if (!ip || sscanf(ip, "%u.%u.%u.%u", &a, &b, &c, &d) != 4) {
            (void)hb_gate_check_target(HB_EFFECT_NET_PROBE, 0, HB_AUTH_SCOPE_TOKEN);
            s_refused = true;
            snprintf(s_refusal, sizeof s_refusal, "joined, but this build has no address to sweep from");
            return HB_OK;
        }
        snprintf(s_net, sizeof s_net, "%u.%u.%u.", a, b, c);
        s_own = (uint8_t)d;
    }
    s_running = true;
    return HB_OK;
}

static hb_result_t start(void) { return begin_sweep(); }

static void stop(void)
{
    s_running = s_done = false;
}

/* One address, its ports in the order the survey names them, stopping at the first answer - a device that answers on
 * 80 does not need 443 asked to be counted, and the page's sentence is about devices rather than ports. */
static void probe_address(unsigned last)
{
    char ip[20];
    snprintf(ip, sizeof ip, "%.15s%u", s_net, last);
    uint8_t mask = 0;
    for (size_t p = 0; p < MYNET_PORTS_N; p++) {
        s_sent++;
        const hb_net_answer_t a = hb_hal_net_probe(ip, PORTS[p], 400);
        s_last = a;
        if (a == HB_NET_OPEN) {
            mask |= (uint8_t)(1u << p);
            if (s_ndev < MYNET_MAX) {
                s_dev[s_ndev].last = (uint8_t)last;
                s_dev[s_ndev].open_mask = mask;
                s_ndev++;
            }
            s_answered++;
            return;
        }
        /* A refusal or a timeout is an answer about the host and the sweep moves on; a gate refusal or the rate limit
         * is an answer about this device, and the sweep stops asking rather than burning the rest of the range. */
        if (a == HB_NET_GATE_REFUSED || a == HB_NET_RATE_LIMITED) {
            s_running = false;
            s_done = true;
            s_refused = (a == HB_NET_GATE_REFUSED);
            if (s_refused) snprintf(s_refusal, sizeof s_refusal, "the gate refused a probe of %.15s: %.60s", ip,
                                    hb_hal_net_last_refusal()[0] ? hb_hal_net_last_refusal() : "no reason recorded");
            return;
        }
    }
}

typedef enum { MN_REFUSED = 0, MN_RUNNING, MN_DONE } mn_state_t;

static mn_state_t state_now(void)
{
    if (s_refused) return MN_REFUSED;
    if (s_running) return MN_RUNNING;
    return MN_DONE;
}

static const char *state_name(mn_state_t s)
{
    return s == MN_REFUSED ? "DEGRADED" : s == MN_RUNNING ? "ASKING" : (s_answered ? "LIST" : "DEGRADED");
}

/* The page's one sentence, and the count is in it on every state that asked anything. */
static void sentence(mn_state_t st, char *out, size_t cap)
{
    if (st == MN_REFUSED) {
        snprintf(out, cap, "%s", s_refusal[0] ? s_refusal : "the gate, which refused the probe");
        return;
    }
    if (st == MN_RUNNING) {
        snprintf(out, cap, "asked %u of %u addresses, %u answered", s_sent ? s_next : 0u, (unsigned)MYNET_ADDRS,
                 s_answered);
        return;
    }
    if (!s_answered) {
        snprintf(out, cap, "asked %u addresses and %u ports, nothing answered - not the same as an empty network",
                 (unsigned)MYNET_ADDRS, s_sent);
        return;
    }
    snprintf(out, cap, "%u devices answered on %s0/24", s_answered, s_net);
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    char b[64], sub[96], sent[192];
    const mn_state_t st = state_now();
    sentence(st, sent, sizeof sent);

    hb_sheet_page_reserve(hb_sheet_say_h());
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENCE > MY NETWORK", "MY NETWORK", state_name(st));
    s_page = pg.page;
    hb_sheet_say_note(sent);
    {
        const int16_t band_h = (int16_t)hb_sheet_say_h();
        lv_obj_t *bl = hb_label(pg.page, sent, s_answered ? HB_C_TXT2 : HB_C_WARN, hb_font_for_cell(5));
        lv_label_set_long_mode(bl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(bl, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(bl, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(bl, 2, 0);
        lv_obj_set_style_pad_top(bl, 1, 0);
    }

    for (size_t i = 0; i < s_ndev && i < MYNET_ROWS; i++) {
        char name[20];
        snprintf(name, sizeof name, "%.15s%u", s_net, (unsigned)s_dev[i].last);
        sub[0] = '\0';
        size_t used = 0;
        for (size_t p = 0; p < MYNET_PORTS_N; p++) {
            if (!(s_dev[i].open_mask & (1u << p))) continue;
            used += (size_t)snprintf(sub + used, sizeof sub - used, "%s%u", used ? ", " : "answers on ",
                                     (unsigned)PORTS[p]);
        }
        hb_sheet_row_static(pg.body, name, sub, "answers", HB_C_TXT2, false);
    }
    if (s_ndev > MYNET_ROWS) {
        snprintf(b, sizeof b, "%u more", (unsigned)(s_ndev - MYNET_ROWS));
        hb_sheet_row_static(pg.body, "Not shown", "the table holds what a body holds", b, HB_C_WARN, false);
    }

    hb_sheet_row_static(pg.body, "Last answer", "what the last address probed said", hb_net_answer_name(s_last),
                        s_last == HB_NET_OPEN ? HB_C_TXT2 : HB_C_WARN, false);
    hb_sheet_row_static(pg.body, "Vendor", "no ARP read in this build",
                        "not read", HB_C_TXT2, false);
    hb_sheet_row_static(pg.body, "Coverage", "IPv4 only; silent devices not listed",
                        "IPv4 only", HB_C_TXT2, false);

    {
        const char *acts[1] = { hb_sheet_back_word() };
        const uint32_t cols[1] = { HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 1, df);
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    if (s_running) {
        if (s_next <= MYNET_ADDRS) {
            if (s_next != s_own) probe_address(s_next);
            s_next++;
        } else {
            s_running = false;
            s_done = true;
        }
    }
    page_fill();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    if (!s_poll) s_poll = lv_timer_create(poll_cb, 120, NULL);
    return s_page;
}

static const hb_app_t APP = {
    .id = "mynet", .name = "My Network", .summary = "What is on the network this device joined",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "wifi",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_my_network_register(void) { return hb_app_register(&APP); }
