#include "hb_web_status.h"
#include "hb_claims.h"
#include "hb_versions.h"
#include <stdio.h>

size_t hb_web_status_body(char *out, size_t n, const hb_sys_state_t *st, int xfer)
{
    if (!out || n == 0) return 0;
    if (!st) { out[0] = 0; return 0; }   /* no state, no body: an object of zeroes reads like a measurement */
    /* The buffer is sized from the format's worst case rather than from a run that happened to fit: the literal
     * bytes are 191, and the widest values are board 24, device 24, fw 12, rules 12, parser 12, uptime 10, heap 10,
     * clock 16, clock_set 5, six counts of 5, xfer 5 - 165 - so 356 bytes plus the NUL, under 384. */
    const int w = snprintf(out, n,
             "{\"board\":\"%s\",\"device\":\"%s\",\"fw\":\"%s\",\"rules\":\"%s\",\"parser\":\"%s\","
             "\"uptime_s\":%lu,\"heap_low_kb\":%lu,\"clock\":\"%s\",\"clock_set\":%s,"
             "\"claims\":{\"proven\":%u,\"unproven\":%u,\"unverified\":%u,\"refused\":%u,\"absent\":%u,"
             "\"rows\":%u},"
             "\"xfer\":%s}\n",
             st->board, st->device_id, HB_FW_VERSION, HB_RULES_VERSION, HB_PARSER_VERSION,
             (unsigned long)st->uptime_s, (unsigned long)st->heap_low_kb, st->clock_src,
             st->clock_set ? "true" : "false",
             (unsigned)hb_claim_count_state(HB_CAP_PROVEN), (unsigned)hb_claim_count_state(HB_CAP_UNPROVEN),
             (unsigned)hb_claim_count_state(HB_CAP_UNVERIFIED), (unsigned)hb_claim_count_state(HB_CAP_REFUSED),
             (unsigned)hb_claim_count_state(HB_CAP_ABSENT), (unsigned)HB_CLAIM_COUNT,
             xfer ? "true" : "false");
    if (w < 0 || (size_t)w >= n) { out[0] = 0; return 0; }
    return (size_t)w;
}
