#include <string.h>
#include "hb_scope.c"
#include "hb_gate.h"
extern hb_boot_state_t g_boot; extern uint32_t g_perms; extern hb_token_status_t g_verify, g_covers;

int main(void)
{
    /* F1a: a verifier refusal is reported and writes nothing to the scope.
     *
     * The old F1 asserted only "if r != HB_OK then the scope is untouched", which is vacuous the moment the
     * refusal is deleted: the function then installs and returns HB_OK, the guard is false, and the proof is
     * green. F1a asserts the refusal is reported as well, and F1b proves the accepted path.
     *
     * WHY THIS BLOCK READ GREEN WITHOUT PROVING ANYTHING. It was unreachable. CBMC zero-initializes objects
     * with static storage, so the stub's `g_verify` was the constant HB_TOKEN_OK and the assumption below had
     * no satisfying path; every assertion in the block was vacuously true. Three plants stayed green -
     * deleting the refusal, writing s_scope.token_installed inside the refusal branch, and writing it at
     * function entry - and a planted __CPROVER_assert(0) after the assumption was "SUCCESS" too, which is what
     * gave it away. run.sh now passes --nondet-static, and with it all three plants fail F1a, so the proof
     * does observe the write it forbids. If that flag is ever dropped, this block goes back to proving
     * nothing while reporting green. */
    {
        hb_scope_init();
        const hb_scope_t before = s_scope;
        uint8_t blob[8]; size_t len;
        __CPROVER_assume(len <= sizeof blob);
        __CPROVER_assume(g_verify != HB_TOKEN_OK);
        const hb_result_t r = hb_scope_install_token(blob, len);
        __CPROVER_assert(r != HB_OK, "F1a a refused token is refused, not installed");
        __CPROVER_assert(s_scope.token_installed == before.token_installed &&
                         s_scope.active == before.active &&
                         s_scope.net_be == before.net_be &&
                         s_scope.mask_be == before.mask_be &&
                         s_scope.expires_ms == before.expires_ms,
                         "F1a a refused token leaves the scope untouched");
    }
    /* F1b: an accepted token is installed, so the OK path is proved too rather than assumed. */
    {
        hb_scope_init();
        uint8_t blob[8]; size_t len;
        __CPROVER_assume(len <= sizeof blob);
        __CPROVER_assume(g_verify == HB_TOKEN_OK);
        const hb_result_t r = hb_scope_install_token(blob, len);
        __CPROVER_assert(r == HB_OK, "F1b an accepted token installs");
        __CPROVER_assert(s_scope.token_installed, "F1b the scope carries the token");
        __CPROVER_assert(s_scope.expires_ms > s_scope.started_ms, "F1b the scope expires after it starts");
    }
    /* F2/F3: confirmed implies a token is installed and the scope is active. */
    {
        __CPROVER_assert(!hb_scope_confirmed() || s_scope.token_installed,
                         "F2 confirmed implies a token is installed");
        __CPROVER_assert(!hb_scope_confirmed() || s_scope.active,
                         "F3 confirmed implies the scope is active");
    }
    /* F4: an ALLOW from the gate implies a token was installed when it was asked. */
    {
        hb_effect_t e; uint32_t ip;
        __CPROVER_assume((unsigned)e < (unsigned)HB_EFFECT__COUNT);
        if (hb_gate_check_target(e, ip, HB_AUTH_SCOPE_TOKEN) == HB_GATE_ALLOW)
            __CPROVER_assert(s_scope.token_installed,
                             "F4 ALLOW implies a token was installed");
    }
    return 0;
}
