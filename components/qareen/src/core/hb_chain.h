#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_crypto.h"

// Evidence chain. h_i = SHA-256(h_{i-1} || counter_u32_le || record).

/* The longest record the chain will hash. It was a literal 256 in hb_chain.c while the evidence
 * writer's own budget for the metadata it hashes was 512, and a real metadata record is about
 * 304 bytes - so every record write returned HB_ERR_ARG at the chain step and no evidence record
 * could be written at all. Nothing caught it because nothing had ever run the writer: the host
 * harness stubbed it and the device has never been flashed. One constant, used by both sides. */
#define HB_CHAIN_RECORD_MAX 512
// Hash chain, not a Merkle tree, on purpose: records arrive one at a time and a
// single append per record is all a handheld can afford.
#define HB_CHAIN_HASH_LEN 32

typedef struct {
    uint8_t  head[HB_CHAIN_HASH_LEN];
    uint32_t count;
} hb_chain_t;

void hb_chain_init(hb_chain_t *c);

// One link, for a verifier that cannot hold every record in memory at once: give
// it the previous head, the counter the record claims, and the record bytes, and
// it returns the next head. hb_chain_append() is this plus bookkeeping.
hb_result_t hb_chain_step(const uint8_t prev[HB_CHAIN_HASH_LEN], uint32_t counter,
                          const void *record, size_t len, uint8_t out[HB_CHAIN_HASH_LEN]);
hb_result_t hb_chain_append(hb_chain_t *c, const void *record, size_t len);

// Recompute a chain from records in the order they claim to be in. Returns
// HB_ERR_CHAIN_ORDER when a counter does not advance by one, HB_ERR_CHAIN_BROKEN
// when the recomputed head differs from the expected head.
hb_result_t hb_chain_verify(const uint8_t *const *records, const size_t *lens, size_t n,
                            const uint8_t expected_head[HB_CHAIN_HASH_LEN]);
