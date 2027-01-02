#include "hb_store.h"
#include "hb_crypto.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "hb_log.h"

#define OFF_NAME 8

const char *hb_cap_kind_dir(hb_cap_kind_t kind)
{
    switch (kind) {
    case HB_CAP_SUBGHZ:  return "subghz";
    case HB_CAP_IR:      return "ir";
    case HB_CAP_IBUTTON: return "ibutton";
    case HB_CAP_NFC:     return "nfc";
    default:             return "other";
    }
}

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

size_t hb_cap_encode(const hb_capture_t *c, uint8_t *out, size_t max)
{
    if (!c || !out) return 0;
    size_t nlen = strnlen(c->name, HB_CAP_NAME_MAX + 1);
    if (nlen < 1 || nlen > HB_CAP_NAME_MAX) return 0;
    if (c->payload_len < 1 || c->payload_len > HB_CAP_PAYLOAD_MAX) return 0;
    if (c->kind < HB_CAP_SUBGHZ || c->kind > HB_CAP_NFC) return 0;
    size_t total = 20 + nlen + c->payload_len + HB_SHA256_LEN;
    if (total > max) return 0;

    memcpy(out, HB_CAP_MAGIC, 4);
    out[4] = HB_CAP_VERSION;
    out[5] = (uint8_t)c->kind;
    out[6] = 0;                       // flags, reserved and must be zero
    out[7] = (uint8_t)nlen;
    memcpy(out + OFF_NAME, c->name, nlen);
    uint8_t *m = out + OFF_NAME + nlen;
    put32(m + 0, c->freq_hz);
    m[4] = (uint8_t)c->bit_count;
    m[5] = (uint8_t)(c->bit_count >> 8);
    m[6] = (uint8_t)c->protocol_id;
    m[7] = (uint8_t)(c->protocol_id >> 8);
    put32(m + 8, c->payload_len);
    memcpy(m + 12, c->payload, c->payload_len);
    size_t body = 20 + nlen + c->payload_len;
    if (hb_sha256(out, body, out + body) != HB_OK) return 0;
    return total;
}

hb_result_t hb_cap_decode(const uint8_t *in, size_t len, hb_capture_t *out)
{
    if (!in || !out) return HB_ERR_ARG;
    if (len < 20 + 1 + 1 + HB_SHA256_LEN) return HB_ERR_CAP_FORMAT;
    if (memcmp(in, HB_CAP_MAGIC, 4) != 0) return HB_ERR_CAP_FORMAT;
    if (in[4] != HB_CAP_VERSION) return HB_ERR_CAP_FORMAT;
    if (in[6] != 0) return HB_ERR_CAP_FORMAT;
    size_t nlen = in[7];
    if (nlen < 1 || nlen > HB_CAP_NAME_MAX) return HB_ERR_CAP_FORMAT;
    if (len < 20 + nlen + 1 + HB_SHA256_LEN) return HB_ERR_CAP_FORMAT;

    const uint8_t *m = in + OFF_NAME + nlen;
    uint32_t plen = get32(m + 8);
    if (plen < 1 || plen > HB_CAP_PAYLOAD_MAX) return HB_ERR_CAP_FORMAT;
    size_t body = 20 + nlen + plen;
    // Exact length: trailing bytes mean this is not a file we wrote.
    if (len != body + HB_SHA256_LEN) return HB_ERR_CAP_FORMAT;

    uint8_t want[HB_SHA256_LEN];
    if (hb_sha256(in, body, want) != HB_OK) return HB_ERR;
    if (memcmp(want, in + body, HB_SHA256_LEN) != 0) return HB_ERR_CAP_HASH;

    memset(out, 0, sizeof *out);
    out->kind = (hb_cap_kind_t)in[5];
    if (out->kind < HB_CAP_SUBGHZ || out->kind > HB_CAP_NFC) return HB_ERR_CAP_FORMAT;
    memcpy(out->name, in + OFF_NAME, nlen);
    out->name[nlen] = 0;
    out->freq_hz = get32(m + 0);
    out->bit_count = (uint16_t)(m[4] | (m[5] << 8));
    out->protocol_id = (uint16_t)(m[6] | (m[7] << 8));
    out->payload_len = plen;
    memcpy(out->payload, m + 12, plen);
    return HB_OK;
}

hb_room_t hb_store_room(hb_result_t usage, uint32_t used_kb, uint32_t total_kb, uint32_t need_kb,
                        uint32_t *free_kb)
{
    if (free_kb) *free_kb = 0;
    /* N3: "the HAL would not answer" and "the card is full" were the same value. A client that filled the card was
     * told the volume could not be measured, which sends an operator to look for a dead bus instead of deleting a
     * file. Unmeasured is the HAL's silence and nothing else; a total of zero is silence about the size too. */
    if (usage != HB_OK || total_kb == 0) return HB_ROOM_UNMEASURED;
    if (total_kb <= used_kb) return HB_ROOM_FULL;
    const uint32_t free = total_kb - used_kb;
    if (free_kb) *free_kb = free;
    return free < need_kb ? HB_ROOM_SHORT : HB_ROOM_OK;
}

bool hb_store_name_ok(const char *n)
{
    if (!n) return false;
    const size_t l = strlen(n);
    if (l == 0 || l > 64) return false;
    if (!strcmp(n, ".") || !strcmp(n, "..")) return false;
    if (strstr(n, "..") || strchr(n, '/') || strchr(n, '\\')) return false;
    for (size_t i = 0; i < l; i++) {
        const char c = n[i];
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

#ifdef HB_HOST_BUILD
/* Q548 closed: how many directory syncs this build has done and which directory the last one was, so a
 * suite can assert that the chain state's rename is synced the way the artifact's is. The device
 * build has no reader for it and pays nothing. */
unsigned hb_store_sync_dir_calls;
char hb_store_sync_dir_last[256];
#endif

/* Open the directory that holds `path` and fsync it, so the rename that put `path`
 * there survives a power cut. Returns false when the filesystem will not do it. */
bool hb_store_sync_dir(const char *path)
{
    char dir[256];   // a store path is a build-time constant and never near this
    const int dn = snprintf(dir, sizeof dir, "%s", path ? path : "");
    if (dn < 0 || dn >= (int)sizeof dir) return false;
    char *slash = strrchr(dir, '/');
    if (!slash) return false;
    if (slash == dir) slash[1] = 0; else *slash = 0;
#ifdef HB_HOST_BUILD
    hb_store_sync_dir_calls++;
    snprintf(hb_store_sync_dir_last, sizeof hb_store_sync_dir_last, "%s", dir);
#endif
    const int fd = open(dir, O_RDONLY);
    if (fd < 0) { HB_LOGW("store", "cannot open %s to sync it", dir); return false; }
    const bool ok = fsync(fd) == 0;
    if (!ok) HB_LOGW("store", "directory %s refused fsync: the rename is not durable", dir);
    close(fd);
    return ok;
}

bool hb_store_out_of_space(int step_errno, hb_room_t room)
{
    if (step_errno == ENOSPC) return true;
    return room == HB_ROOM_FULL || room == HB_ROOM_SHORT;
}

hb_result_t hb_cap_write(const char *path, const hb_capture_t *c)
{
    if (!path || !c) return HB_ERR_ARG;
    uint8_t buf[HB_CAP_FILE_MAX];
    size_t n = hb_cap_encode(c, buf, sizeof buf);
    if (!n) return HB_ERR_CAP_ROOM;

    char tmp[256];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return HB_ERR_ARG;
    FILE *f = fopen(tmp, "wb");
    if (!f) return HB_ERR;
    size_t wrote = fwrite(buf, 1, n, f);
    bool ok = (wrote == n) && (fflush(f) == 0) && (fsync(fileno(f)) == 0);
    fclose(f);
    if (!ok) { remove(tmp); return HB_ERR; }
    if (rename(tmp, path) != 0) { remove(tmp); return HB_ERR; }
    /* The bytes are durable but the name is not: a power cut right after the rename
     * can lose the directory entry while the data survives, so the file the caller was
     * told about may not exist after a restart (Q93). Best effort by design - FAT on
     * this part may refuse to fsync a directory, and a refused fsync is logged, not
     * turned into a write failure the caller cannot act on. */
    hb_store_sync_dir(path);
    return HB_OK;
}

hb_result_t hb_cap_read(const char *path, hb_capture_t *out)
{
    if (!path || !out) return HB_ERR_ARG;
    FILE *f = fopen(path, "rb");
    if (!f) return HB_ERR;
    uint8_t buf[HB_CAP_FILE_MAX + 1];
    size_t n = fread(buf, 1, sizeof buf, f);
    bool over = (n > HB_CAP_FILE_MAX);
    fclose(f);
    if (over) return HB_ERR_CAP_FORMAT;
    return hb_cap_decode(buf, n, out);
}

bool hb_cap_path(char *out, size_t n, const char *root, const hb_cap_kind_t kind, const char *name)
{
    if (!out || !root || !name || !name[0]) return false;
    // A capture name is a file name, not a path: a separator or a leading dot
    // would write outside the directory it was given.
    for (const char *p = name; *p; p++) {
        char ch = *p;
        bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                  (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.' || ch == ' ';
        if (!ok) return false;
    }
    if (name[0] == '.') return false;
    int w = snprintf(out, n, "%s/captures/%s/%s.qcap", root, hb_cap_kind_dir(kind), name);
    return w > 0 && (size_t)w < n;
}
