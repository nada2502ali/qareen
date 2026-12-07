#include <string.h>
#include "hb_scope.c"
#include "hb_gate.h"
extern hb_boot_state_t g_boot; extern uint32_t g_perms; extern hb_token_status_t g_verify, g_covers;

int main(void)
{
    /* F1: an install that is refused writes nothing to the scope. */
    {
        hb_scope_init();
        const hb_scope_t before = s_scope;
        uint8_t blob[8]; size_t len;
        __CPROVER_assume(len <= sizeof blob);
        const hb_result_t r = hb_scope_install_token(blob, len);
        if (r != HB_OK) {
            __CPROVER_assert(s_scope.token_installed == before.token_installed &&
                             s_scope.active == before.active &&
                             s_scope.net_be == before.net_be &&
                             s_scope.mask_be == before.mask_be &&
                             s_scope.expires_ms == before.expires_ms,
                             "F1 a refused token leaves the scope untouched");
        }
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
        if (hb_gate_check_target(e, ip) == HB_GATE_ALLOW)
            __CPROVER_assert(s_scope.token_installed,
                             "F4 ALLOW implies a token was installed");
    }
    return 0;
}
