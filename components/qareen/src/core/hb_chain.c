#include "hb_chain.h"
#include <string.h>

// Genesis is all zeroes: the first record links to nothing that came before it.
void hb_chain_init(hb_chain_t *c)
{
    if (!c) return;
    memset(c->head, 0, sizeof(c->head));
    c->count = 0;
}

static hb_result_t link(const uint8_t prev[HB_CHAIN_HASH_LEN], uint32_t counter,
                        const void *record, size_t len, uint8_t out[HB_CHAIN_HASH_LEN])
{
    /* 548 bytes of stack on a path that already holds the record itself. The alternative is an
     * incremental hash (prev, counter, record in three updates) with no copy at all; that is the
     * better shape and is recorded as such, but it changes the hash path and this fix does not. */
    uint8_t buf[HB_CHAIN_HASH_LEN + 4 + HB_CHAIN_RECORD_MAX];
    if (len > HB_CHAIN_RECORD_MAX) return HB_ERR_ARG;
    memcpy(buf, prev, HB_CHAIN_HASH_LEN);
    buf[HB_CHAIN_HASH_LEN + 0] = (uint8_t)(counter);
    buf[HB_CHAIN_HASH_LEN + 1] = (uint8_t)(counter >> 8);
    buf[HB_CHAIN_HASH_LEN + 2] = (uint8_t)(counter >> 16);
    buf[HB_CHAIN_HASH_LEN + 3] = (uint8_t)(counter >> 24);
    if (len) memcpy(buf + HB_CHAIN_HASH_LEN + 4, record, len);
    return hb_sha256(buf, HB_CHAIN_HASH_LEN + 4 + len, out);
}

hb_result_t hb_chain_step(const uint8_t prev[HB_CHAIN_HASH_LEN], uint32_t counter,
                          const void *record, size_t len, uint8_t out[HB_CHAIN_HASH_LEN])
{
    if (!prev || !out) return HB_ERR_ARG;
    return link(prev, counter, record, len, out);
}

hb_result_t hb_chain_append(hb_chain_t *c, const void *record, size_t len)
{
    if (!c) return HB_ERR_ARG;
    uint8_t next[HB_CHAIN_HASH_LEN];
    hb_result_t r = link(c->head, c->count + 1, record, len, next);
    if (r != HB_OK) return r;
    memcpy(c->head, next, sizeof(next));
    c->count++;
    return HB_OK;
}

hb_result_t hb_chain_verify(const uint8_t *const *records, const size_t *lens, size_t n,
                            const uint8_t expected_head[HB_CHAIN_HASH_LEN])
{
    if ((!records || !lens) && n > 0) return HB_ERR_ARG;
    uint8_t head[HB_CHAIN_HASH_LEN];
    memset(head, 0, sizeof(head));
    for (size_t i = 0; i < n; i++) {
        // Records are stored with their counter in the first four bytes so a
        // reordered export can be caught before any hashing.
        if (lens[i] < 5) return HB_ERR_CHAIN_BROKEN;
        uint32_t counter = (uint32_t)records[i][0] | ((uint32_t)records[i][1] << 8) |
                           ((uint32_t)records[i][2] << 16) | ((uint32_t)records[i][3] << 24);
        if (counter != i + 1) return HB_ERR_CHAIN_ORDER;
        uint8_t next[HB_CHAIN_HASH_LEN];
        hb_result_t r = link(head, counter, records[i] + 4, lens[i] - 4, next);
        if (r != HB_OK) return r;
        memcpy(head, next, sizeof(head));
    }
    if (!expected_head) return HB_OK;
    return memcmp(head, expected_head, HB_CHAIN_HASH_LEN) == 0 ? HB_OK : HB_ERR_CHAIN_BROKEN;
}
