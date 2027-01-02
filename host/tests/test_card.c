// deps: ../../components/qareen/src/core/hb_card.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// The card: the state read, and the one destructive thing the product does to it.
//
// The erase is behind a yes, and the cases below are the two ways that can go wrong in opposite directions: a call with
// no yes that removes something anyway, and a call with a yes that removes nothing and answers HB_OK - a person who
// believes they wiped a card they still have. Both are checked against the filesystem, not against the return code
// alone: the count is the proof, and the files are the evidence the count is about.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "hb_hal.h"
#include "hb_card.h"

void stub_storage_set(bool mounted, uint32_t used_kb, uint32_t total_kb);
static int s_pass, s_fail;
static void check(const char *what, long got, long want)
{
    if (got == want) { s_pass++; printf("ok   %s\n", what); }
    else { s_fail++; printf("FAIL %s: got %ld want %ld\n", what, got, want); }
}

static void write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f) { printf("  cannot create %s\n", path); return; }
    fwrite(text, 1, strlen(text), f);
    fclose(f);
}

static bool exists(const char *path) { struct stat st; return stat(path, &st) == 0; }

int main(void)
{
    char root[] = "/tmp/hb-card-XXXXXX";
    if (!mkdtemp(root)) { printf("test_card: cannot make a scratch card\n"); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    char sub[256], f1[256], f2[256], keep[256];
    snprintf(sub, sizeof sub, "%s/captures", root);
    mkdir(sub, 0777);
    snprintf(f1, sizeof f1, "%s/captures/a.qcap", root);
    snprintf(f2, sizeof f2, "%s/captures/b.qcap", root);
    snprintf(keep, sizeof keep, "%s/captures", root);
    write_file(f1, "one");
    write_file(f2, "two");

    stub_storage_set(true, 100, 1000);
    unsigned removed = 99;
    /* The refusal that has to come before anything else: no yes, and the card is not touched - and the count comes back
     * zero rather than the stale 99 the caller passed in. */
    check("a call with no yes is refused", hb_card_erase(false, &removed), HB_ERR_ARG);
    check("and it removes nothing", (long)(exists(f1) && exists(f2)), 1);
    check("and it reports nothing removed", (long)removed, 0);

    /* A card that is not there is not an empty card. */
    stub_storage_set(false, 0, 0);
    check("erasing a card that is not mounted is refused", hb_card_erase(true, &removed), HB_ERR_NO_HW);
    check("and nothing was removed by it", (long)(exists(f1) && exists(f2)), 1);

    /* The yes. */
    stub_storage_set(true, 100, 1000);
    check("a card that is there erases", hb_card_erase(true, &removed), HB_OK);
    check("and the count is the two files that were on it", (long)removed, 2);
    check("and both are gone from the card", (long)(exists(f1) || exists(f2)), 0);
    check("and the directory the device writes into is still there", (long)exists(keep), 1);

    /* Idempotent, and honest about it: a second erase removes nothing and still answers OK. */
    removed = 99;
    check("erasing an empty card answers OK", hb_card_erase(true, &removed), HB_OK);
    check("and reports zero removed", (long)removed, 0);

    /* The state read follows the HAL rather than remembering the first answer. */
    stub_storage_set(true, 0, 0);
    check("a mounted volume reads as present", hb_card_state(), HB_CARD_PRESENT);
    stub_storage_set(false, 0, 0);
    check("and an unmounted one reads as no card", hb_card_state(), HB_CARD_ABSENT);

    rmdir(keep);
    rmdir(root);
    printf("test_card: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
