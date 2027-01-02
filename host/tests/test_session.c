// deps: ../../components/qareen/src/core/hb_session.c
// The browser's door: a code that is single use and expires, and a session that dies of quiet or of a reboot. Every case
// is a clock the test controls, because the questions are about time and reuse and not about a socket.
#include "hb_session.h"
#include <stdio.h>
#include <string.h>

static int checks, failures;

static void ok(const char *what, int cond)
{
    checks++;
    if (!cond) { printf("FAIL %s\n", what); failures++; }
}

static void eqi(const char *what, long got, long want)
{
    checks++;
    if (got != want) { printf("FAIL %s: got %ld, want %ld\n", what, got, want); failures++; }
}

int main(void)
{
    char sid[HB_SESSION_ID_LEN + 1], sid2[HB_SESSION_ID_LEN + 1];
    hb_session_clear();

    /* A code is six characters and it is what the screen shows. */
    const char *code = hb_session_code_new(1000);
    eqi("the code is six characters", (long)strlen(code), HB_SESSION_CODE_LEN);
    ok("and it is the one the screen shows", hb_session_code_shown(1000) != NULL);

    /* A wrong code burns the real one: the guess must cost the attacker the door. */
    eqi("a wrong code is refused", hb_session_exchange("zzzzzz", 2000, sid, sizeof sid), HB_ERR);
    ok("and the real code is dead with it", hb_session_exchange(code, 2000, sid, sizeof sid) != HB_OK);

    /* The right code opens one session, and only once. */
    hb_session_clear();
    code = hb_session_code_new(1000);
    char copy[HB_SESSION_CODE_LEN + 1];
    memcpy(copy, code, sizeof copy);
    eqi("the right code opens a session", hb_session_exchange(copy, 2000, sid, sizeof sid), HB_OK);
    eqi("the session id is thirty-two characters", (long)strlen(sid), HB_SESSION_ID_LEN);
    ok("and it is live", hb_session_ok(sid, 3000));
    eqi("the same code a second time is refused", hb_session_exchange(copy, 3000, sid2, sizeof sid2), HB_ERR);

    /* An expired code is refused, and so is an empty session. */
    hb_session_clear();
    code = hb_session_code_new(1000);
    memcpy(copy, code, sizeof copy);
    ok("a code past its two minutes is not shown", hb_session_code_shown(1000 + HB_SESSION_CODE_MS + 1) == NULL);
    eqi("and it is refused at the door", hb_session_exchange(copy, 1000 + HB_SESSION_CODE_MS + 1, sid, sizeof sid), HB_ERR);
    ok("an empty session is never live", !hb_session_ok("", 5000));
    ok("nor is a null one", !hb_session_ok(NULL, 5000));

    /* A session dies after thirty minutes of quiet, and a request inside that window keeps it alive. */
    hb_session_clear();
    code = hb_session_code_new(0);
    memcpy(copy, code, sizeof copy);
    eqi("a session for the idle case", hb_session_exchange(copy, 0, sid, sizeof sid), HB_OK);
    ok("alive at twenty-nine minutes", hb_session_ok(sid, HB_SESSION_IDLE_MS - 1000));
    ok("and still alive a minute later, because that request refreshed it", hb_session_ok(sid, HB_SESSION_IDLE_MS + 1000));
    ok("dead after thirty quiet minutes", !hb_session_ok(sid, 2 * HB_SESSION_IDLE_MS + 10000));

    /* A reboot clears everything: a session written down would be a credential on a card anyone can take. */
    hb_session_clear();
    code = hb_session_code_new(0);
    memcpy(copy, code, sizeof copy);
    eqi("a session before the reboot", hb_session_exchange(copy, 0, sid, sizeof sid), HB_OK);
    ok("is live", hb_session_ok(sid, 100));
    hb_session_clear();
    ok("and gone after it", !hb_session_ok(sid, 200));
    ok("with no session left live", !hb_session_ok(sid, 200));
    ok("and no code shown", hb_session_code_shown(200) == NULL);

    printf("test_session: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
