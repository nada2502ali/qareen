// deps: (none: the generated table is included, and the selector is read as source)
/* The board selector, resolved the way the auditor asked for it: every Kconfig option the projbuild
 * offers, through the generated selector, against the generated table.
 *
 * The defect this replaces: built_profile() was hand-written and named table positions. The table is in
 * the alphabetical order of the manifest file names, and the dash in t-embed-cc1101.json sorts below the
 * dot in t-embed.json, so every branch selected another board's profile - the shipped configuration built
 * the Cardputer profile on a T-Embed CC1101 - and HB_BOARD_SAFE_S3, the one option whose purpose is "no
 * panel, no radios", had no branch at all and fell through to t-embed.
 *
 * A test that listed five boards would have passed through all of that. This one reads the options out of
 * main/Kconfig.projbuild, so an option with no branch is a failure by construction. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "hb_board_profile.h"
#include "../../components/qareen/boards/hb_manifest_gen.c"

static int failures, checks;

static void check(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

static int idx_of(const char *id)
{
    for (size_t i = 0; i < sizeof s_profiles / sizeof s_profiles[0]; i++)
        if (strcmp(s_profiles[i].id, id) == 0) return (int)i;
    return -1;
}

/* HB_BOARD_T_EMBED_CC1101 -> t-embed-cc1101 */
static void option_to_id(const char *opt, char *out, size_t n)
{
    const char *p = strncmp(opt, "HB_BOARD_", 9) == 0 ? opt + 9 : opt;
    size_t j = 0;
    for (; *p && j + 1 < n; p++) out[j++] = (*p == '_') ? '-' : (char)tolower((unsigned char)*p);
    out[j] = 0;
}

int main(void)
{
    const size_t n = sizeof s_profiles / sizeof s_profiles[0];
    check("the table is not empty", n > 0);

    /* Unique ids, so a resolve is never ambiguous. */
    for (size_t i = 0; i < n; i++)
        for (size_t j = i + 1; j < n; j++)
            check("profile ids are unique", strcmp(s_profiles[i].id, s_profiles[j].id) != 0);

    /* Every option in the projbuild, and the branch that answers it. */
    /* The path is stated, not inherited from the directory this binary was started in (Q822): HB_REPO_ROOT is the
     * repository root, set by the runner; the relative path is only what a developer running it by hand from the build
     * directory gets. */
    char kpath[600];
    const char *repo = getenv("HB_REPO_ROOT");
    if (repo && *repo) snprintf(kpath, sizeof kpath, "%s/main/Kconfig.projbuild", repo);
    else snprintf(kpath, sizeof kpath, "../../main/Kconfig.projbuild");
    FILE *k = fopen(kpath, "r");
    check("main/Kconfig.projbuild opens", k != NULL);
    if (!k) printf("  looked for it at %s\n", kpath);
    char options[16][48];
    int nopt = 0;
    if (k) {
        char line[512];
        while (fgets(line, sizeof line, k) && nopt < 16) {
            char *c = strstr(line, "config HB_BOARD_");
            if (!c) continue;
            snprintf(options[nopt], sizeof options[0], "%s", c + strlen("config "));
            for (char *q = options[nopt]; *q; q++) if (!isalnum((unsigned char)*q) && *q != '_') { *q = 0; break; }
            nopt++;
        }
        fclose(k);
    }
    check("the projbuild offers at least one board", nopt > 0);

    /* The generated selector: option -> index, as written. */
    char gpath[600];
    if (repo && *repo) snprintf(gpath, sizeof gpath, "%s/components/qareen/boards/hb_manifest_gen.c", repo);
    else snprintf(gpath, sizeof gpath, "../../components/qareen/boards/hb_manifest_gen.c");
    FILE *g = fopen(gpath, "r");
    check("the generated table opens", g != NULL);
    char bopt[16][48];
    int bidx[16], nb = 0, else_safe = 0, have_safe_define = 0;
    if (g) {
        char line[512], pending[48] = "";
        while (fgets(line, sizeof line, g)) {
            char *c = strstr(line, "CONFIG_HB_BOARD_");
            if (c && (strstr(line, "#if ") || strstr(line, "#elif "))) {
                snprintf(pending, sizeof pending, "%s", c + strlen("CONFIG_"));
                for (char *q = pending; *q; q++) if (!isalnum((unsigned char)*q) && *q != '_') { *q = 0; break; }
                continue;
            }
            char *r = strstr(line, "return &s_profiles[");
            if (r && pending[0] && nb < 16) {
                int v = -1;
                if (sscanf(r, "return &s_profiles[%d]", &v) == 1) {
                    snprintf(bopt[nb], sizeof bopt[0], "%s", pending);
                    bidx[nb] = v;
                    nb++;
                    pending[0] = 0;
                }
            }
            if (strstr(line, "return &s_profiles[HB_SAFE_PROFILE_INDEX]")) else_safe++;
            if (strstr(line, "#define HB_SAFE_PROFILE_INDEX")) have_safe_define++;
        }
        fclose(g);
    }

    check("the generated selector has a branch for every option it answers", nb == nopt);
    for (int i = 0; i < nopt; i++) {
        int found = -1;
        for (int j = 0; j < nb; j++) if (strcmp(bopt[j], options[i]) == 0) { found = bidx[j]; break; }
        char what[96], id[48];
        option_to_id(options[i], id, sizeof id);
        snprintf(what, sizeof what, "%s resolves to %s", options[i], id);
        check(what, found >= 0 && found < (int)n && strcmp(s_profiles[found].id, id) == 0);
        if (found >= 0 && found < (int)n && strcmp(s_profiles[found].id, id) != 0)
            printf("     %s -> s_profiles[%d] is %s\n", options[i], found, s_profiles[found].id);
    }
    for (int j = 0; j < nb; j++) {
        int seen = 0;
        for (int i = 0; i < nopt; i++) if (strcmp(bopt[j], options[i]) == 0) seen = 1;
        check("every branch answers an option the projbuild offers", seen);
    }

    check("the safe profile index is named once", have_safe_define == 1);
    check("the no-symbol fallback uses the named safe index", else_safe == 1);
    check("the named safe index is the safe profile", idx_of("safe-s3") == HB_SAFE_PROFILE_INDEX);

    printf("board order: %d checks, %d failures (%d options, %d branches)\n", checks, failures, nopt, nb);
    return failures ? 1 : 0;
}
