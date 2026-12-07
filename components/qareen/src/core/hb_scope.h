#pragma once
#include "hb_types.h"

typedef struct {
    char id[HB_ID_LEN];
    char name[32];
    char cidr[20];
    uint32_t net_be;      // network address, network byte order
    uint32_t mask_be;
    uint64_t started_ms;
    uint64_t expires_ms;
    bool confirmed;
    bool active;
} hb_scope_t;

void hb_scope_init(void);
hb_result_t hb_scope_begin(const char *name, const char *cidr, uint32_t minutes);
hb_result_t hb_scope_confirm(void);     // the explicit confirmation step
void hb_scope_end(void);
bool hb_scope_active(void);
bool hb_scope_confirmed(void);
bool hb_scope_allows(uint32_t ip_be);
uint32_t hb_scope_denied(void);         // out-of-scope attempts, shown in the audit log
const hb_scope_t *hb_scope_current(void);
hb_result_t hb_scope_parse_cidr(const char *cidr, uint32_t *net_be, uint32_t *mask_be);
