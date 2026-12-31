/* A5: the socket the probe needs, behind the HAL, so the host build answers from a fixture and the device build is the
 * only place a real socket exists.
 *
 * Two things this file refuses to do. It will not probe a host the gate has not allowed: the target is passed to the
 * gate as an address, which is the whole reason HB_EFFECT_NET_PROBE declares that it needs one - a probe with no
 * target is a refusal the gate records, not a guess this file makes. And it will not run faster than the stated gap:
 * a device that walks a /24 as fast as the stack will let it is doing something the person holding it did not ask
 * for, so the gap is a number here and the same number is on the page.
 *
 * The answer is the measurement. A refused connect, a timeout and an open port are three sentences, and the page
 * needs all three: "refused" means something is there and said no, "no answer in 400 ms" means something may be there
 * and did not reply, and "open" means it answered. A bool would make the first two the same word. */
#include "hb_hal.h"
#include "../src/core/hb_gate.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#ifndef HB_HOST_BUILD
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#endif

static const char *s_last_refusal;

const char *hb_hal_net_last_refusal(void) { return s_last_refusal ? s_last_refusal : ""; }

const char *hb_net_answer_name(hb_net_answer_t a)
{
    switch (a) {
    case HB_NET_REFUSED:       return "refused";
    case HB_NET_TIMEOUT:       return "no answer";
    case HB_NET_OPEN:          return "open";
    case HB_NET_GATE_REFUSED:  return "refused by the gate";
    case HB_NET_RATE_LIMITED:  return "rate limited";
    default:                   return "unknown";
    }
}

#ifdef HB_HOST_BUILD
/* A5: the probe, answered from a fixture. Three cases, because the page has three sentences and a fixture that could
 * only produce one of them would let the other two ship untested: HB_FAKE_NET=refused, =timeout, =open. Unset means
 * nothing answered - the honest state of a host with no network - and the gate is asked first in every case, so a
 * refusal here is the gate's refusal and not the fixture's. */
hb_net_answer_t hb_hal_net_probe(const char *ip, uint16_t port, uint32_t timeout_ms)
{
    (void)timeout_ms;
    if (!ip || !ip[0] || port == 0) return HB_NET_GATE_REFUSED;
    {
        uint32_t be = 0;
        unsigned a, b, c, d;
        if (sscanf(ip, "%u.%u.%u.%u", &a, &b, &c, &d) == 4)
            be = (uint32_t)(a | (b << 8) | (c << 16) | (d << 24));   /* lwIP's byte order on the wire */
        const hb_gate_decision_t g = hb_gate_check_target(HB_EFFECT_NET_PROBE, be, HB_AUTH_SCOPE_TOKEN);
        if (g != HB_GATE_ALLOW) { s_last_refusal = hb_gate_decision_name(g); return HB_NET_GATE_REFUSED; }
    }
    const char *what = getenv("HB_FAKE_NET");
    if (!what || !what[0]) return HB_NET_TIMEOUT;
    if (strcmp(what, "refused") == 0) return HB_NET_REFUSED;
    if (strcmp(what, "open") == 0) return HB_NET_OPEN;
    if (strcmp(what, "ratelimit") == 0) return HB_NET_RATE_LIMITED;
    return HB_NET_TIMEOUT;
}

#else
static uint32_t s_last_probe_ms;

hb_net_answer_t hb_hal_net_probe(const char *ip, uint16_t port, uint32_t timeout_ms)
{
    if (!ip || !ip[0] || port == 0) return HB_NET_GATE_REFUSED;

    struct in_addr addr;
    if (inet_aton(ip, &addr) == 0) return HB_NET_GATE_REFUSED;

    /* The gate, with the target, before a socket exists. A refusal is the gate's to record and this file's to report;
     * it is not this file's to work around. */
    const hb_gate_decision_t d = hb_gate_check_target(HB_EFFECT_NET_PROBE, (uint32_t)addr.s_addr,
                                                      HB_AUTH_SCOPE_TOKEN);
    if (d != HB_GATE_ALLOW) return HB_NET_GATE_REFUSED;

    /* The stated rate: a gap between probes, measured from the last one this device made. A caller that ignores it
     * gets an answer that says so rather than a slower connect it cannot see. */
    const uint32_t now = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    if (s_last_probe_ms && (uint32_t)(now - s_last_probe_ms) < HB_NET_PROBE_MIN_GAP_MS) return HB_NET_RATE_LIMITED;
    s_last_probe_ms = now;

    const int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return HB_NET_GATE_REFUSED;   /* no socket is not an answer about the host */

    const int flags = fcntl(s, F_GETFL, 0);
    (void)fcntl(s, F_SETFL, flags | O_NONBLOCK);

    struct sockaddr_in to;
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    to.sin_addr = addr;

    hb_net_answer_t answer;
    const int rc = connect(s, (struct sockaddr *)&to, sizeof to);
    if (rc == 0) {
        answer = HB_NET_OPEN;
    } else if (errno != EINPROGRESS) {
        /* The stack refused before the connect was even in flight: that is a refusal, not a timeout. */
        answer = HB_NET_REFUSED;
    } else {
        fd_set wfds, efds;
        FD_ZERO(&wfds);
        FD_ZERO(&efds);
        FD_SET(s, &wfds);
        FD_SET(s, &efds);
        struct timeval tv;
        tv.tv_sec = (time_t)(timeout_ms / 1000u);
        tv.tv_usec = (suseconds_t)((timeout_ms % 1000u) * 1000u);
        const int ready = select(s + 1, NULL, &wfds, &efds, &tv);
        if (ready == 0) {
            answer = HB_NET_TIMEOUT;
        } else if (ready < 0) {
            answer = HB_NET_TIMEOUT;   /* the stack could not say: not an answer about the host */
        } else {
            int err = 0;
            socklen_t len = sizeof err;
            if (getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &len) != 0) answer = HB_NET_TIMEOUT;
            else if (err == 0) answer = HB_NET_OPEN;
            else if (err == ECONNREFUSED) answer = HB_NET_REFUSED;
            else answer = HB_NET_TIMEOUT;   /* EHOSTUNREACH, ETIMEDOUT and the rest: nothing answered */
        }
    }
    close(s);
    return answer;
}
#endif /* HB_HOST_BUILD */
