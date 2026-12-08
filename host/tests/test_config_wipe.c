// deps: ../../components/qareen/src/core/hb_config.c ../tests/stub_nvs.c
// Q383: hb_config_init() must not erase the partition, and the two conditions that used to reach
// nvs_flash_erase() must come back as different codes.
//
// The assertion that matters is a call count, not a return value: the pre-fix code erased and then
// returned HB_OK when the second init succeeded, so a suite that only checked the result would have
// passed on the defect. This one checks both.
//
// What this cannot show: that a real partition keeps its contents. The fake answers for the NVS
// driver; nothing here is evidence about flash.
#include <stdio.h>
#include <string.h>
#include "hb_config.h"
#include "hb_types.h"
#include "nvs.h"
#include "nvs_flash.h"

static int failures, checks;
static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

int main(void)
{
    nvs_fake_reset();
    nvs_fake_init_error(ESP_ERR_NVS_NEW_VERSION_FOUND);
    check("a newer layout is its own code", hb_config_init() == HB_ERR_VERSION);
    check("a newer layout is not erased", nvs_fake_erases() == 0);
    check("and the namespace was not opened over it", nvs_fake_opens() == 0);

    nvs_fake_reset();
    nvs_fake_init_error(ESP_ERR_NVS_NO_FREE_PAGES);
    check("a full partition is its own code", hb_config_init() == HB_ERR_FULL);
    check("a full partition is not erased", nvs_fake_erases() == 0);
    check("and the namespace was not opened over it", nvs_fake_opens() == 0);

    nvs_fake_reset();
    check("a healthy partition opens", hb_config_init() == HB_OK);
    check("a healthy boot erases nothing", nvs_fake_erases() == 0);
    check("and the namespace is open", nvs_fake_opens() == 1);

    nvs_fake_reset();
    check("the erase is still the one path that erases", hb_config_erase() == HB_OK);
    check("and it went through erase_all", nvs_fake_erase_all_calls() == 1);
    check("and it erased no partition", nvs_fake_erases() == 0);

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
