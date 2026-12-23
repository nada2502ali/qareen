// deps: ../../components/qareen/src/net/hb_web_status.c ../../components/qareen/src/core/hb_claims.c
// N7: the status body carries the fifth claim bucket and the total, so a client can check that the numbers add up.
// Nothing in the tree read either one - the format lived in the esp-only handler, so the object that carries the sum
// was the one object no test could parse, and check_fields read the two keys as written and unlisted.
//
// The builder moved into hb_web_status.c, which has no ESP-IDF dependency, and this suite is its reader: it parses the
// body the device would send, holds the five buckets to the total, and holds the total to the register's row count. A
// bucket that stopped being written, or a total that stopped matching the rows, fails here rather than on a page.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "hb_claims.h"
#include "hb_web_status.h"

static int s_pass, s_fail;

static void check(const char *what, int ok, const char *detail)
{
    if (ok) s_pass++;
    else { s_fail++; printf("FAIL %s%s%s\n", what, detail && *detail ? ": " : "", detail ? detail : ""); }
}

static int num_after(const char *body, const char *key, long *out)
{
    char pat[32];
    snprintf(pat, sizeof pat, "\"%s\":", key);
    const char *p = strstr(body, pat);
    if (!p) return 0;
    p += strlen(pat);
    char *end = NULL;
    const long v = strtol(p, &end, 10);
    if (end == p) return 0;
    *out = v;
    return 1;
}

int main(void)
{
    /* The state the device would pass: the builder takes it rather than fetching it, so this suite links nothing but
     * the builder and the claim register, and the body it reads is the one the handler sends. */
    hb_sys_state_t st;
    memset(&st, 0, sizeof st);
    snprintf(st.board, sizeof st.board, "fixture-board");
    snprintf(st.device_id, sizeof st.device_id, "fixture-device");
    snprintf(st.clock_src, sizeof st.clock_src, "fixture-clock");
    st.uptime_s = 42;
    st.heap_low_kb = 7;
    st.clock_set = true;

    char body[384];
    const size_t n = hb_web_status_body(body, sizeof body, &st, 0);
    check("the body is built", n > 0, "");
    if (n == 0) { printf("%d passed, %d failed\n", s_pass, s_fail); return 1; }
    check("the builder reports the bytes it wrote", n == strlen(body), "");
    check("the body is one line", body[strlen(body) - 1] == '\n' && strchr(body, '\n') == body + strlen(body) - 1, "");

    static const char *const bucket[5] = { "proven", "unproven", "unverified", "refused", "absent" };
    static const hb_cap_state_t state[5] = { HB_CAP_PROVEN, HB_CAP_UNPROVEN, HB_CAP_UNVERIFIED, HB_CAP_REFUSED,
                                             HB_CAP_ABSENT };
    long sum = 0, v = 0;
    for (int i = 0; i < 5; i++) {
        const int found = num_after(body, bucket[i], &v);
        char what[64];
        snprintf(what, sizeof what, "the %s bucket is in the body", bucket[i]);
        check(what, found, "");
        if (!found) continue;
        char detail[64];
        snprintf(detail, sizeof detail, "the body says %ld, the register counts %u", v,
                 (unsigned)hb_claim_count_state(state[i]));
        check("the bucket is the register's count", v == (long)hb_claim_count_state(state[i]), detail);
        sum += v;
    }
    const int rows_found = num_after(body, "rows", &v);
    check("the total is in the body", rows_found, "");
    if (rows_found) {
        char detail[80];
        snprintf(detail, sizeof detail, "the body says %ld, the register holds %u rows", v, (unsigned)HB_CLAIM_COUNT);
        check("the total is the register's row count", v == (long)HB_CLAIM_COUNT, detail);
        snprintf(detail, sizeof detail, "the five buckets add up to %ld, the total says %ld", sum, v);
        check("the five buckets add up to the total", sum == v, detail);
    }

    /* The handler passes the one fact it alone knows, and it must reach the body: a transfer switch that renders as
     * "false" on a device with transfer on is the same class of defect as a count nothing reads. */
    char on[384];
    const size_t m = hb_web_status_body(on, sizeof on, &st, 1);
    check("the body is built with transfer on", m > 0, "");
    check("transfer on says true", strstr(on, "\"xfer\":true") != NULL, "");
    check("transfer off says false", strstr(body, "\"xfer\":false") != NULL, "");

    /* A body that does not fit is not a body: the caller must not send a truncation, and the buffer is left empty so a
     * handler that ignored the return would send nothing rather than half an object. */
    char small[16];
    memset(small, 'x', sizeof small);
    const size_t s = hb_web_status_body(small, sizeof small, &st, 0);
    check("a buffer too small returns zero", s == 0, "");
    check("a buffer too small is left empty", small[0] == '\0', "");

    /* A body with no state behind it is not a body: the handler passes what the device measured, and a caller that
     * passed nothing must get nothing rather than an object full of zeroes that reads like a measurement. */
    char none[384];
    memset(none, 'x', sizeof none);
    check("a missing state returns zero", hb_web_status_body(none, sizeof none, NULL, 0) == 0, "");
    check("a missing state leaves the buffer empty", none[0] == '\0', "");

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
