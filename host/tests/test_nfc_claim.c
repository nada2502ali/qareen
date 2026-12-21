// deps: ../../components/qareen/interfaces/hb_hal_nfc.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// C14's row against the function it names.
//
// The review found the row saying "hb_hal_nfc_poll() reads one UID" while the
// build refuses: the reader is detected, and the ISO14443A polling loop is not
// enabled, so the call returns an error with a reader on the bus as well as
// without one. A row that names a function must say what that function does, so
// the two are measured together here: the refusal, and the sentence that has to
// describe it.
#include "hb_hal.h"
#include "hb_claims.h"
#include <stdio.h>
#include <string.h>

/* stub_hal.c has no module list, and the device's comes from the board probe.
 * This suite supplies the two states the row has to be true in: no reader, and a
 * reader present. */
static int s_with_reader;

size_t hb_hal_modules(hb_module_t *out, size_t max)
{
    if (!s_with_reader || !out || max == 0) return 0;
    memset(out, 0, sizeof out[0]);
    snprintf(out[0].id, sizeof out[0].id, "nfc");
    out[0].present = true;
    return 1;
}

static int s_fail, s_pass;
#define CHECK(cond, name) do { \
    if (cond) { s_pass++; } \
    else { s_fail++; printf("FAIL %s (line %d)\n", name, __LINE__); } \
} while (0)

int main(void)
{
    char uid[40];

    s_with_reader = 0;
    CHECK(hb_hal_nfc_poll(uid, sizeof uid) == HB_ERR_NO_HW, "no reader on the bus: HB_ERR_NO_HW");

    s_with_reader = 1;
    CHECK(hb_hal_nfc_present(), "the reader is seen when it is there");
    const hb_result_t with_reader = hb_hal_nfc_poll(uid, sizeof uid);
    CHECK(with_reader == HB_ERR, "a reader present: HB_ERR, because polling is not enabled in this build");
    CHECK(with_reader != HB_OK, "no UID is ever read in this build");
    CHECK(uid[0] == 0, "the UID buffer comes back empty");

    const hb_claim_t *c14 = hb_claim_by_id("C14");
    CHECK(c14 != NULL, "C14 is in the register");
    if (c14) {
        CHECK(c14->decision == HB_DEC_STUB, "C14 is a stub");
        CHECK(strstr(c14->why, "HB_ERR") != NULL, "the row names the error the call returns");
        CHECK(strstr(c14->why, "reads one UID") == NULL, "the row does not claim a read the build refuses");
    }

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
