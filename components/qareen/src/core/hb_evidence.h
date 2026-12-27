#pragma once
/* Q160: the space the evidence chain keeps in hand. The evidence writer refuses to start a
 * record that would eat it; the upload path must refuse BEFORE it, or a client filling the
 * inbox can starve the chain that is the reason the device exists. One constant, both
 * readers. */
#define HB_EVIDENCE_RESERVE_KB 64u

#include "hb_types.h"
#include "hb_chain.h"

// Minimal, real evidence handling: write the artifact, hash it, then record it.
// The index line is appended last so a truncated write never claims a complete
// artifact.
hb_result_t hb_evidence_init(void);
hb_result_t hb_evidence_case_begin(const char *case_id, const char *name);
/* The labelled override: opens the case although the chain could not be vouched for, and the case record says
 * so in its own field. `why` is the verifier's sentence, kept in the record rather than only on the screen. */
hb_result_t hb_evidence_case_begin_unverified(const char *case_id, const char *name, const char *why);
/* The verifier's sentence when the last open was refused, so the screen can name the link that failed. */
const char *hb_evidence_case_refusal(void);
/* Whether the case in force was opened on a chain the device had verified. True for every open that was not
 * the override, and true before any case is open. */
bool hb_evidence_case_chain_verified(void);
/* Begins a case with a generated id and an optional name: namespace then counter, the counter from NVS. The id is
 * never taken from a person - see docs/DECISIONS.md - and the name is for a human reading a list later, so a case
 * with no name is not broken. */
hb_result_t hb_evidence_case_new(const char *name);
const char *hb_evidence_case(void);
/* True when the case is open and the device will file nothing into it, because the chain on the card does not agree
 * with the chain this device holds. `why` carries the cause for the surfaces that print it. Reading and export are
 * unaffected: this is about what may be added, not about what may be seen. */
bool hb_evidence_case_readonly(char *why, size_t wn);
hb_result_t hb_evidence_write(const char *filename, const void *data, size_t len,
                              const char *source_app, char *out_sha, size_t sha_len);
size_t hb_evidence_count(void);
/* Q331: the writer's in-flight count and its high-water mark. For the host concurrency test:
 * the peak must be 1, whatever the FreeRTOS port returns. */
int hb_evidence_in_flight(void);
int hb_evidence_in_flight_peak(void);

/* The chain head the case directory currently records, and how many records it
 * covers. Zero count and a zero head mean nothing has been recorded yet. */
void hb_evidence_chain_head(uint8_t out[HB_CHAIN_HASH_LEN], uint32_t *count);

/* Recompute the chain from the card: every artifact re-hashed, every metadata
 * record re-linked in index order, and the result compared with the saved head.
 * Refuses with the first thing it found wrong, named. This is the "verify the
 * case" action; it reads only. */
hb_result_t hb_evidence_verify(char *why, size_t wn);

/* Q652 part 3: whether this device can seal a record at all. False until a provisioning station exists and this board
 * has been through it, which is the reason every surface gives for a record that says NOT SEALED. It answers the same
 * question the writer asks before it builds a record, so a page cannot say "sealed" about a device that writes unsealed
 * ones. */
bool hb_evidence_sealing(void);

/* The saved head against a signature from the provisioning station. Says nothing
 * about the records: use hb_evidence_verify() for that. */
hb_result_t hb_evidence_verify_head_sig(const uint8_t *sig, size_t siglen, uint32_t key_id);

/* Writes a signed head checkpoint for the open case, after checking it is one this build can read and that the chain
 * on the card is the chain this device holds, and that the head named in the blob is the head this device holds (Q523 closed). Takes the blob from its caller: the device does not sign its own head.
 * why, when given, receives a sentence naming what refused it. */
hb_result_t hb_evidence_checkpoint_write(const uint8_t *blob, size_t len, char *why, size_t wn);
