#pragma once
#include "hb_types.h"

void hb_perm_init(void);
uint32_t hb_perm_granted(void);
bool hb_perm_check(uint32_t mask);
hb_result_t hb_perm_grant(uint32_t mask);      // operator action, logged
hb_result_t hb_perm_revoke(uint32_t mask);
void hb_perm_revoke_all(void);
const char *hb_perm_name(uint32_t bit);
