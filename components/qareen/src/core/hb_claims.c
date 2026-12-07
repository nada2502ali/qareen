#include "hb_claims.h"
/* The register is header-only today; this TU exists so the table is compiled
 * and its size is visible to the build. */
int hb_claims_count(void) { return (int)HB_CLAIM_COUNT; }
