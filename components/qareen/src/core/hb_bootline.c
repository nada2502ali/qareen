/* Item 6. See hb_bootline.h. */
#include "hb_bootline.h"
#include "hb_log.h"
#include "hb_sys.h"
#include "hb_build.h"

void hb_boot_line_log(const char *board, const char *profile, unsigned apps)
{
    /* The hash is the image's, not the tree's now: HB_BUILD_COMMIT is what this binary was compiled from, and "-dirty"
     * says the tree it was built in was not a commit. A reader matching a line to a commit needs both. */
    HB_LOGI("boot", "board %s profile %s, %u applications, build %s%s, boot %08lx",
            board ? board : "", profile ? profile : "", apps,
            HB_BUILD_COMMIT, HB_BUILD_DIRTY ? "-dirty" : "", (unsigned long)hb_boot_id());
}
