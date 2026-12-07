#include "hb_web.h"
#include "hb_netmgr.h"
#include "hb_sys.h"
#include "hb_claims.h"
#include "hb_evidence.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "hb_versions.h"
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "esp_http_server.h"

static httpd_handle_t s_srv;

static bool token_ok(httpd_req_t *r)
{
    char q[96], tok[24];
    if (httpd_req_get_url_query_str(r, q, sizeof q) != ESP_OK) return false;
    if (httpd_query_key_value(q, "token", tok, sizeof tok) != ESP_OK) return false;
    const char *want = hb_netmgr_token();
    size_t a = strlen(want), b = strlen(tok);
    unsigned diff = (unsigned)(a != b);
    for (size_t i = 0; i < a && i < b; i++) diff |= (unsigned)(want[i] ^ tok[i]);
    return diff == 0;
}

static esp_err_t deny(httpd_req_t *r, const char *why)
{
    httpd_resp_set_status(r, "401 Unauthorized");
    httpd_resp_sendstr(r, why);
    HB_LOGW("web", "refused: %s", why);
    return ESP_OK;
}

static esp_err_t index_get(httpd_req_t *r)
{
    if (!token_ok(r)) return deny(r, "token required");
    static const char page[] =
        "<!doctype html><meta charset=utf-8><title>Qareen</title>"
        "<style>body{background:#080b09;color:#e6f0e4;font:14px ui-monospace,monospace;padding:24px}"
        "a{color:#b0fc3a}</style><h1>Qareen</h1>"
        "<p>Status: <a href=\"/status?token=TOKEN\">/status</a></p>"
        "<p>Files: <a href=\"/files?token=TOKEN\">/files</a> (only when transfer is enabled)</p>";
    char buf[sizeof page + 32];
    const char *t = hb_netmgr_token();
    // The token is echoed into the links so the page is usable, which is exactly
    // why this page is only served to a client that already has it.
    size_t n = 0;
    for (const char *p = page; *p && n + 40 < sizeof buf; p++) {
        if (p[0] == 'T' && !strncmp(p, "TOKEN", 5)) { n += (size_t)snprintf(buf + n, sizeof buf - n, "%s", t); p += 4; }
        else buf[n++] = *p;
    }
    buf[n] = 0;
    httpd_resp_set_type(r, "text/html");
    httpd_resp_send(r, buf, (ssize_t)n);
    return ESP_OK;
}

static esp_err_t status_get(httpd_req_t *r)
{
    if (!token_ok(r)) return deny(r, "token required");
    const hb_sys_state_t *st = hb_sys_state();
    char b[320];
    snprintf(b, sizeof b,
             "{\"board\":\"%s\",\"device\":\"%s\",\"fw\":\"%s\",\"rules\":\"%s\",\"parser\":\"%s\","
             "\"uptime_s\":%lu,\"heap_low_kb\":%lu,\"clock\":\"%s\",\"clock_set\":%s,"
             "\"claims\":{\"proven\":%u,\"unproven\":%u,\"unverified\":%u,\"refused\":%u},"
             "\"xfer\":%s}\n",
             st->board, st->device_id, HB_FW_VERSION, HB_RULES_VERSION, HB_PARSER_VERSION,
             (unsigned long)st->uptime_s, (unsigned long)st->heap_low_kb, st->clock_src,
             st->clock_set ? "true" : "false",
             (unsigned)hb_claim_count_state(HB_CAP_PROVEN), (unsigned)hb_claim_count_state(HB_CAP_UNPROVEN),
             (unsigned)hb_claim_count_state(HB_CAP_UNVERIFIED), (unsigned)hb_claim_count_state(HB_CAP_REFUSED),
             hb_netmgr_xfer_enabled() ? "true" : "false");
    httpd_resp_set_type(r, "application/json");
    httpd_resp_send(r, b, (ssize_t)strlen(b));
    return ESP_OK;
}

// Every component is given an explicit precision so the compiler can prove the
// result fits, and so a long mount point can never push the name out of the
// buffer it was checked against.
static void capture_path(char *out, size_t n, const char *leaf)
{
    snprintf(out, n, "%.100s/cases/%.16s/captures/%.64s",
             hb_hal_storage_root(), hb_evidence_case(), leaf ? leaf : "");
}

// Where a received file lands. Not the case's captures directory: that is where
// the device writes artifacts it has hashed and chained, and a file pushed in
// from the network has neither, so an upload parked there would be an artifact
// that looks like evidence and is not. The inbox is also how a signed scope token
// reaches the device, which is why receiving one cannot require a token first.
static void inbox_path(char *out, size_t n, const char *leaf)
{
    snprintf(out, n, "%.100s/inbox/%.64s", hb_hal_storage_root(), leaf ? leaf : "");
}

static bool name_ok(const char *n)
{
    size_t l = strlen(n);
    if (l == 0 || l > 64) return false;
    if (strstr(n, "..") || strchr(n, '/') || strchr(n, '\\')) return false;
    for (size_t i = 0; i < l; i++) {
        char c = n[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '.' || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

static esp_err_t files_get(httpd_req_t *r)
{
    if (!token_ok(r)) return deny(r, "token required");
    if (!hb_netmgr_xfer_enabled()) return deny(r, "file transfer is off on this device");
    char dir[192];
    capture_path(dir, sizeof dir, "");
    httpd_resp_set_type(r, "application/json");
    httpd_resp_sendstr_chunk(r, "{\"files\":[");
    DIR *d = opendir(dir);
    bool first = true;
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.' || !name_ok(e->d_name)) continue;
            char item[96];
            snprintf(item, sizeof item, "%s\"%.64s\"", first ? "" : ",", e->d_name);
            httpd_resp_sendstr_chunk(r, item);
            first = false;
        }
        closedir(d);
    }
    httpd_resp_sendstr_chunk(r, "]}\n");
    httpd_resp_sendstr_chunk(r, NULL);
    return ESP_OK;
}

static esp_err_t get_file(httpd_req_t *r)
{
    if (!token_ok(r)) return deny(r, "token required");
    if (!hb_netmgr_xfer_enabled()) return deny(r, "file transfer is off on this device");
    char q[128], name[68];
    if (httpd_req_get_url_query_str(r, q, sizeof q) != ESP_OK ||
        httpd_query_key_value(q, "name", name, sizeof name) != ESP_OK || !name_ok(name))
        return deny(r, "bad name");
    char path[256];
    capture_path(path, sizeof path, name);
    FILE *f = fopen(path, "rb");
    if (!f) { httpd_resp_set_status(r, "404 Not Found"); httpd_resp_sendstr(r, "no such capture"); return ESP_OK; }
    httpd_resp_set_type(r, "application/octet-stream");
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) httpd_resp_send_chunk(r, buf, (ssize_t)n);
    fclose(f);
    httpd_resp_send_chunk(r, NULL, 0);
    return ESP_OK;
}

static esp_err_t put_file(httpd_req_t *r)
{
    if (!token_ok(r)) return deny(r, "token required");
    if (!hb_netmgr_xfer_enabled()) return deny(r, "file transfer is off on this device");
    char q[128], name[68];
    if (httpd_req_get_url_query_str(r, q, sizeof q) != ESP_OK ||
        httpd_query_key_value(q, "name", name, sizeof name) != ESP_OK || !name_ok(name))
        return deny(r, "bad name");
    if (r->content_len <= 0 || r->content_len > 256 * 1024) {
        httpd_resp_set_status(r, "413 Payload Too Large");
        httpd_resp_sendstr(r, "limit is 256 KB");
        return ESP_OK;
    }
    char dir[128], path[256];
    inbox_path(dir, sizeof dir, "");
    mkdir(dir, 0777);
    inbox_path(path, sizeof path, name);
    FILE *f = fopen(path, "wb");
    if (!f) { httpd_resp_set_status(r, "507 Insufficient Storage"); httpd_resp_sendstr(r, "cannot write"); return ESP_OK; }
    char buf[512];
    int left = r->content_len;
    while (left > 0) {
        int want = left < (int)sizeof buf ? left : (int)sizeof buf;
        int got = httpd_req_recv(r, buf, (size_t)want);
        if (got <= 0) { fclose(f); remove(path); httpd_resp_set_status(r, "400 Bad Request"); httpd_resp_sendstr(r, "receive failed"); return ESP_OK; }
        fwrite(buf, 1, (size_t)got, f);
        left -= got;
    }
    fclose(f);
    HB_LOGI("web", "stored inbox/%s (%d bytes)", name, (int)r->content_len);
    httpd_resp_sendstr(r, "stored in inbox\n");
    return ESP_OK;
}

hb_result_t hb_web_start(void)
{
    if (s_srv) return HB_OK;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 8;
    cfg.lru_purge_enable = true;
    if (httpd_start(&s_srv, &cfg) != ESP_OK) { s_srv = NULL; return HB_ERR; }
    static const httpd_uri_t u_index = { .uri = "/", .method = HTTP_GET, .handler = index_get };
    static const httpd_uri_t u_status = { .uri = "/status", .method = HTTP_GET, .handler = status_get };
    static const httpd_uri_t u_files = { .uri = "/files", .method = HTTP_GET, .handler = files_get };
    static const httpd_uri_t u_get = { .uri = "/get", .method = HTTP_GET, .handler = get_file };
    static const httpd_uri_t u_put = { .uri = "/put", .method = HTTP_POST, .handler = put_file };
    httpd_register_uri_handler(s_srv, &u_index);
    httpd_register_uri_handler(s_srv, &u_status);
    httpd_register_uri_handler(s_srv, &u_files);
    httpd_register_uri_handler(s_srv, &u_get);
    httpd_register_uri_handler(s_srv, &u_put);
    HB_LOGI("web", "http on, token required, transfer %s", hb_netmgr_xfer_enabled() ? "on" : "off");
    return HB_OK;
}

void hb_web_stop(void)
{
    if (!s_srv) return;
    httpd_stop(s_srv);
    s_srv = NULL;
}

bool hb_web_running(void) { return s_srv != NULL; }
