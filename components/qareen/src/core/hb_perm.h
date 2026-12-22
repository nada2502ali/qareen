#pragma once
#include "hb_types.h"

void hb_perm_init(void);
uint32_t hb_perm_granted(void);
bool hb_perm_check(uint32_t mask);
hb_result_t hb_perm_grant(uint32_t mask);      // operator action, logged
/* N1: the console could revoke every grant and could not make one, so a bit an app needs and the Settings page
 * does not offer was unreachable for the life of the device. The token is the short name a person types. */
bool hb_perm_from_name(const char *name, uint32_t *out);
hb_result_t hb_perm_revoke(uint32_t mask);
void hb_perm_revoke_all(void);
const char *hb_perm_name(uint32_t bit);
