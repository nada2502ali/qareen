// deps: (none - the result names live in hb_types.h)
// Q576: the NFC page printed one string for two unrelated facts - "no tag / polling not enabled in this build" - so a
// person holding a tag against a reader that answers on I2C was told there was no tag, when the firmware never sent a
// poll. The HAL now answers HB_ERR_NOT_IMPL when the reader is there and the poll is not, and the page prints that
// name, so the two facts are two sentences. This asserts the sentences are different and say the right thing: the
// merged string failed exactly here.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_types.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    const char *no_hw = hb_result_name(HB_ERR_NO_HW);
    const char *not_impl = hb_result_name(HB_ERR_NOT_IMPL);
    printf("  no module:        %s\n  not implemented:  %s\n", no_hw, not_impl);
    check("the two answers are two sentences", strcmp(no_hw, not_impl) != 0);
    check("the not-implemented sentence says the build", strstr(not_impl, "build") != NULL);
    check("neither sentence blames the tag",
          strstr(no_hw, "tag") == NULL && strstr(not_impl, "tag") == NULL);
    check("success is not either of them",
          strcmp(hb_result_name(HB_OK), not_impl) != 0 && strcmp(hb_result_name(HB_OK), no_hw) != 0);
    printf("nfc strings: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
