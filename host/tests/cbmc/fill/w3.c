#include <string.h>
#include "hb_scope.c"
#include "hb_gate.h"
extern hb_boot_state_t g_boot; extern uint32_t g_perms; extern hb_token_status_t g_verify, g_covers;
int main(void) {
    hb_scope_init();
    g_verify = HB_TOKEN_OK; g_covers = HB_TOKEN_OK; g_perms = 0xffffffffu;
    uint8_t blob[4];
    (void)hb_scope_install_token(blob, sizeof blob);
    g_boot = HB_BOOT_UNCHECKED;
    __CPROVER_assert(hb_gate_check_target(HB_EFFECT_SCOPED_APP, 0, HB_AUTH_SCOPE_TOKEN) != HB_GATE_ALLOW,
                     "W3 an unchecked image is never allowed");
    return 0;
}
