// deps: ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_token.c ../tests/stub_hal.c ../tests/stub_log.c
// libs: mbedcrypto
// Q213 closed: the terminal printed hb_scope_mode_str() under the label "expiry", so an operator asking when
// their authority ends was shown "expiry session cap". This suite asserts what the line has to say
// instead: a bound and an expiry, each labelled, and never the word "expiry" alone with a mode after
// it. The token branches need a signed token, which test_token.c builds; what is reachable here is
// asserted, and the assertion that bites on the old string is the one looking for a labelled expiry.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include "hb_scope.h"
#include "hb_time.h"
#include "hb_event.h"
#include "hb_crypto.h"
#include "hb_evidence.h"

/* The scope calls three services this suite does not test: the clock, the event bus and the token
 * verifier. They are inputs here, and they are named so a reader can see what was replaced. */
hb_clock_t hb_time_clock(void) { return HB_CLOCK_SNTP; }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b)
{ (void)t; (void)a; (void)b; return HB_OK; }
hb_result_t hb_crypto_verify_msg(const void *m, size_t l, const uint8_t *sig, size_t sl, uint32_t k)
{ (void)m; (void)l; (void)sig; (void)sl; (void)k; return HB_ERR_MANIFEST_KEY; }


/* Q321 closed: the scope reaches a record path now. The suite counts the records and keeps the last one; nothing here
 * writes a card, because what is under test is when a record is written, not how it lands. */
static int s_records;
static char s_last_record[256];
hb_result_t hb_evidence_write(const char *filename, const void *data, size_t len, const char *source,
                              char *out_sha, size_t sha_len)
{
    (void)filename; (void)source;
    if (out_sha && sha_len) out_sha[0] = 0;
    s_records++;
    const size_t n = len < sizeof s_last_record - 1 ? len : sizeof s_last_record - 1;
    memcpy(s_last_record, data, n);
    s_last_record[n] = 0;
    return HB_OK;
}

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    char line[256] = "";

    hb_scope_init();
    hb_scope_bound_line(line, sizeof line);
    printf("  no scope: %s", line);
    check("with nothing active the bound says none", strstr(line, "bound none") != NULL);
    check("and the expiry says why there is none", strstr(line, "expires nothing is active") != NULL);

    check("a scope begins", hb_scope_begin("test", "lab assessment", "10.0.0.0/8", 30) == HB_OK);
    hb_scope_bound_line(line, sizeof line);
    printf("  session, no token: %s", line);
    check("an active scope has a bound line", strstr(line, "bound ") != NULL);
    check("and an expiry line", strstr(line, "expires ") != NULL);
    check("the expiry carries a span, not a label", strstr(line, "min from now") != NULL);
    check("the bound says nothing is authorised without a token",
          strstr(line, "no token installed") != NULL);
    check("the old string is gone: no bare 'expiry <mode>'", strstr(line, "expiry session") == NULL);

    /* The defect was a label with a mode after it. No reachable state may produce one. */
    check("no state prints 'expiry ' followed by a mode", strstr(line, "expiry wall") == NULL &&
                                                          strstr(line, "expiry session") == NULL &&
                                                          strstr(line, "expiry none") == NULL);

    /* Q213 closed, second call site: the mission screen's Expiry row takes this value. */
    {
        char ex[64] = "";
        hb_scope_expiry_value(ex, sizeof ex);
        printf("  expiry value: %s\n", ex);
        check("the expiry value carries a span, not a mode", strstr(ex, "min") != NULL);
        check("and says no token is installed", strstr(ex, "no token") != NULL);
        check("it never returns the mode string", strstr(ex, "session cap") == NULL &&
                                                 strstr(ex, "wall window") == NULL);
    }

    /* Q226 closed: the last 59 seconds before the end and the first minute after it printed the same string,
     * "0 min from now" - the line said about to end at the moment it had ended and the gate was
     * refusing. A zero-length session is the reachable form of that boundary on this clock. */
    check("a scope with no time left begins", hb_scope_begin("test", "boundary", "10.0.0.0/8", 0) == HB_OK);
    /* Queue row 38: this suite read the live monotonic clock at a millisecond boundary. A zero-length session
     * expires at the millisecond it began, and whether the read landed in that same millisecond was up to the
     * machine: one run in 200 printed "closed" and passed, the next printed "expired" and failed the two
     * assertions below. The wait is the controlled form - a monotonic clock always advances by at least the
     * time asked for, and load can only make it longer - so the boundary is crossed by construction rather
     * than by luck. Nothing here reads an instant and hopes. */
    {
        struct timespec wait = { 0, 2 * 1000 * 1000 };   /* 2 ms, past a millisecond boundary */
        nanosleep(&wait, NULL);
    }
    hb_scope_bound_line(line, sizeof line);
    printf("  at the boundary: %s", line);
    check("the line says the scope has ended, not that 0 minutes remain",
          strstr(line, "ended") != NULL || strstr(line, "expired") != NULL);
    check("and it does not print '0 min from now'", strstr(line, "0 min from now") == NULL);
    {
        char exb[64] = "";
        hb_scope_expiry_value(exb, sizeof exb);
        printf("  expiry at the boundary: %s\n", exb);
        check("the expiry value at the boundary does not say 0 min", strstr(exb, "0 min") == NULL);
    }

    /* The end is tested on a scope that has NOT expired, because those are two different sentences on this page:
     * ending one that already ran out leaves "the scope X has ended" rather than "nothing is active", and which
     * one this suite saw was the same race as above. Both are now reached on purpose. */
    check("a live scope begins", hb_scope_begin("test", "closing", "10.0.0.0/8", 30) == HB_OK);
    hb_scope_end();
    hb_scope_bound_line(line, sizeof line);
    check("ending a live scope returns to 'nothing is active'",
          strstr(line, "expires nothing is active") != NULL);


    /* Q321 closed/Q532 closed: the lifecycle reaches a record path, and it is the transition that writes, not the call. The two
     * assertions belong together: a fix that writes on every call passes the first and fails the second, and a fix
     * that writes nothing passes the second and fails the first. */
    {
        const int b0 = s_records;
        /* Q583 closed: the gate loop below used to run against a scope opened with 0 minutes, whose expiry is its own start
         * instant (hb_scope.c:63 - expires_ms = started_ms + minutes * 60000, so 0 means expires at once), so "no
         * transition during a thousand calls" held only while those thousand calls stayed inside the same
         * millisecond. That is a margin of zero: it passes on a fast host and fails when the machine is loaded, and
         * it was read as a flaky suite rather than as a test that assumes a state it does not hold. The gate is that
         * the transition writes and the call does not, so the loop runs against a scope that cannot expire during it
         * and the expiry is reached on purpose afterwards. */
        check("a scope opens", hb_scope_begin("test", "recorded", "10.0.0.0/8", 5) == HB_OK);
        check("opening one writes exactly one record", s_records - b0 == 1);
        printf("  open record: %s\n", s_last_record);
        check("the record carries the state before and the state after",
              strstr(s_last_record, "\"before\":\"none\"") != NULL &&
              strstr(s_last_record, "\"after\":\"requested\"") != NULL);
        check("and it carries what opened it", strstr(s_last_record, "\"origin\":\"test\"") != NULL);
        const int b1 = s_records;
        for (int i = 0; i < 1000; i++) (void)hb_scope_active();
        check("a thousand gate checks with no transition write nothing", s_records == b1);
        /* Now the expiry, on a scope whose end instant is its start: opened deliberately, not raced into. */
        check("a scope at its end instant opens", hb_scope_begin("test", "expiring", "10.0.0.0/8", 0) == HB_OK);
        const int b2 = s_records;
        {
            struct timespec w = { 0, 2 * 1000 * 1000 };
            nanosleep(&w, NULL);
        }
        (void)hb_scope_active();
        check("the expiry writes exactly one record", s_records - b2 == 1);
        printf("  end record: %s\n", s_last_record);
        check("and it says which state it left",
              strstr(s_last_record, "\"after\":\"none\"") != NULL &&
              strstr(s_last_record, "\"before\":\"requested\"") != NULL);
    }

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
