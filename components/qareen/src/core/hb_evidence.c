#include "hb_evidence.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include "mbedtls/sha256.h"
#include "esp_timer.h"
#include "hb_log.h"
#include "hb_hal.h"
#include "hb_scope.h"
#include "hb_config.h"
#include "hb_versions.h"
#include "hb_time.h"

static char s_case[24] = "CASE-0001";
static char s_case_name[40] = "unassigned";
static size_t s_count;

hb_result_t hb_evidence_init(void)
{
    hb_config_get_str("case", s_case, sizeof(s_case), "CASE-0001");
    hb_config_get_str("case_name", s_case_name, sizeof(s_case_name), "unassigned");
    s_count = 0;
    return HB_OK;
}

hb_result_t hb_evidence_case_begin(const char *case_id, const char *name)
{
    if (!case_id || !case_id[0]) return HB_ERR_ARG;
    snprintf(s_case, sizeof(s_case), "%s", case_id);
    snprintf(s_case_name, sizeof(s_case_name), "%s", name ? name : "unassigned");
    // The package declares its own versions once, at the top, so a reader does
    // not have to trust that every artifact came from the same build.
    char cpath[96];
    snprintf(cpath, sizeof(cpath), "%s/cases/%s/case.json", hb_hal_storage_root(), s_case);
    char cdir[64];
    snprintf(cdir, sizeof(cdir), "%s/cases/%s", hb_hal_storage_root(), s_case);
    mkdir(cdir, 0777);
    FILE *cf = fopen(cpath, "w");
    if (cf) {
        fprintf(cf, "{\"case\":\"%s\",\"name\":\"%s\",\"rules\":\"%s\",\"parser\":\"%s\","
                    "\"fw\":\"%s\",\"anchor\":\"none\"}\n",
                s_case, s_case_name, HB_RULES_VERSION, HB_PARSER_VERSION, HB_FW_VERSION);
        fclose(cf);
    }
    hb_config_set_str("case", s_case);
    hb_config_set_str("case_name", s_case_name);
    HB_LOGI("evidence", "case %s (%s)", s_case, s_case_name);
    return HB_OK;
}

const char *hb_evidence_case(void) { return s_case; }

static void hex(const uint8_t *in, size_t n, char *out, size_t on)
{
    static const char *d = "0123456789abcdef";
    size_t j = 0;
    for (size_t i = 0; i < n && j + 2 < on; i++) { out[j++] = d[in[i] >> 4]; out[j++] = d[in[i] & 0xF]; }
    out[j] = 0;
}

hb_result_t hb_evidence_write(const char *filename, const void *data, size_t len,
                              const char *source_app, char *out_sha, size_t sha_len)
{
    if (!filename || !data || !hb_hal_storage_mounted()) return HB_ERR_NO_HW;

    char dir[64], path[96], sha[65];
    snprintf(dir, sizeof(dir), "%s/cases/%s/captures", hb_hal_storage_root(), s_case);
    mkdir(dir, 0777);
    snprintf(path, sizeof(path), "%s/%s", dir, filename);

    // Temp, flush, rename: a power cut mid-write leaves the previous artifact
    // intact rather than a half file with a good name. Then the bytes are read
    // back and hashed, because a write that returned success is not the same
    // thing as a file that can be read.
    char tmp[112];
    snprintf(tmp, sizeof(tmp), "%s.part", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) { HB_LOGE("evidence", "cannot open %s", tmp); return HB_ERR; }
    size_t wrote = fwrite(data, 1, len, f);
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) { fclose(f); remove(tmp); HB_LOGE("evidence", "flush failed %s", tmp); return HB_ERR; }
    fclose(f);
    if (wrote != len) { remove(tmp); HB_LOGE("evidence", "short write %s", tmp); return HB_ERR; }
    if (rename(tmp, path) != 0) { remove(tmp); HB_LOGE("evidence", "rename failed %s", path); return HB_ERR; }

    {
        FILE *v = fopen(path, "rb");
        if (!v) { HB_LOGE("evidence", "read back failed %s", path); return HB_ERR; }
        uint8_t *back = (uint8_t *)malloc(len ? len : 1);
        size_t got = back ? fread(back, 1, len, v) : 0;
        fclose(v);
        bool same = back && got == len && memcmp(back, data, len) == 0;
        free(back);
        if (!same) { remove(path); HB_LOGE("evidence", "read back differs %s", path); return HB_ERR; }
    }

    uint8_t digest[32];
    mbedtls_sha256((const unsigned char *)data, len, digest, 0);
    hex(digest, 32, sha, sizeof(sha));

    char mdir[64], mpath[112];
    snprintf(mdir, sizeof(mdir), "%s/cases/%s/metadata", hb_hal_storage_root(), s_case);
    mkdir(mdir, 0777);
    snprintf(mpath, sizeof(mpath), "%s/%s.json", mdir, filename);
    // A wall-clock time is only recorded when the clock has been disciplined;
    // otherwise the record carries the monotonic millisecond and says so.
    const char *tsrc = hb_time_source_str();
    time_t t = (time_t)hb_time_unix();
    FILE *m = fopen(mpath, "w");
    if (m) {
        // A device clock is not evidence of when something happened. The record
        // carries its time source explicitly and an anchor slot that only an
        // RFC 3161 timestamp can fill; an unanchored record is never described
        // as timestamped.
        fprintf(m, "{\"file\":\"%s\",\"bytes\":%u,\"sha256\":\"%s\",\"source\":\"%s\","
                   "\"assessment\":\"%s\",\"time_unix\":%ld,\"time_source\":\"%s\","
                   "\"monotonic_ms\":%llu,\"anchor\":\"none\",\"rules\":\"%s\",\"parser\":\"%s\",\"fw\":\"%s\"}\n",
                filename, (unsigned)len, sha, source_app ? source_app : "?",
                hb_scope_current()->id[0] ? hb_scope_current()->id : "none",
                (long)t, tsrc,
                (unsigned long long)(esp_timer_get_time() / 1000),
                HB_RULES_VERSION, HB_PARSER_VERSION, HB_FW_VERSION);
        fclose(m);
    }

    char ipath[96];
    snprintf(ipath, sizeof(ipath), "%s/cases/%s/index.jsonl", hb_hal_storage_root(), s_case);
    FILE *i = fopen(ipath, "a");
    if (i) {
        fprintf(i, "{\"file\":\"%s\",\"sha256\":\"%s\",\"ms\":%lu,\"rules\":\"%s\",\"parser\":\"%s\"}\n",
                filename, sha, (unsigned long)(esp_timer_get_time() / 1000),
                HB_RULES_VERSION, HB_PARSER_VERSION);
        fclose(i);
    }
    s_count++;
    if (out_sha && sha_len) snprintf(out_sha, sha_len, "%s", sha);
    HB_LOGI("evidence", "%s saved (%u bytes)", filename, (unsigned)len);
    return HB_OK;
}

size_t hb_evidence_count(void) { return s_count; }
