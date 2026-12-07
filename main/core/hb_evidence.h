#pragma once
#include "hb_types.h"

// Minimal, real evidence handling: write the artifact, hash it, then record it.
// The index line is appended last so a truncated write never claims a complete
// artifact.
hb_result_t hb_evidence_init(void);
hb_result_t hb_evidence_case_begin(const char *case_id, const char *name);
const char *hb_evidence_case(void);
hb_result_t hb_evidence_write(const char *filename, const void *data, size_t len,
                              const char *source_app, char *out_sha, size_t sha_len);
size_t hb_evidence_count(void);
