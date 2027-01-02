#include "hb_web.h"
#include "hb_web_status.h"
#include "hb_netmgr.h"
#include "hb_sys.h"
#include "hb_claims.h"
#include "hb_evidence.h"
#include "hb_effect.h"
#include "hb_gate.h"
#include "hb_store.h"
#include "hb_hal.h"
#include <errno.h>
#include "hb_log.h"
#include "esp_timer.h"
#include "hb_versions.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>   // fsync, fileno
#include <dirent.h>
#include <sys/stat.h>
#include "esp_http_server.h"
#include "mbedtls/sha256.h"
#include "hb_session.h"
#include "esp_timer.h"

static httpd_handle_t s_srv;

/* The refusal helpers are defined below the handlers that use them, and the session door is the first of those, so the
 * two it answers with are declared here. */
static esp_err_t deny_token(httpd_req_t *r, const char *why);
static esp_err_t deny_bad(httpd_req_t *r, const char *why);

/* The session cookie, if the request carries a live one. The value is read out of the Cookie header by name and
 * compared by the session core in fixed time; nothing here decides what a session is. */
static bool session_cookie_ok(httpd_req_t *r)
{
    char cookies[160];
    if (httpd_req_get_hdr_value_str(r, "Cookie", cookies, sizeof cookies) != ESP_OK) return false;
    const char *at = strstr(cookies, "qsession=");
    if (!at) return false;
    at += strlen("qsession=");
    char sid[HB_SESSION_ID_LEN + 1];
    size_t n = 0;
    while (at[n] && at[n] != ';' && at[n] != ' ' && n < HB_SESSION_ID_LEN) { sid[n] = at[n]; n++; }
    sid[n] = 0;
    return hb_session_ok(sid, (uint32_t)(esp_timer_get_time() / 1000));
}

/* The door the code opens: a POST carrying the code the device is showing, answered with the session cookie. The code
 * is burned by the exchange whatever the answer is, so a wrong guess costs the real code. */
static esp_err_t session_post(httpd_req_t *r)
{
    char body[16];
    const int n = httpd_req_recv(r, body, sizeof body - 1);
    if (n <= 0) return deny_bad(r, "no code in the request");
    body[n] = 0;
    char sid[HB_SESSION_ID_LEN + 1];
    if (hb_session_exchange(body, (uint32_t)(esp_timer_get_time() / 1000), sid, sizeof sid) != HB_OK)
        return deny_token(r, "the code did not match");
    char cookie[80];
    snprintf(cookie, sizeof cookie, "qsession=%s; HttpOnly; SameSite=Strict; Path=/", sid);
    httpd_resp_set_hdr(r, "Set-Cookie", cookie);
    httpd_resp_set_status(r, "303 See Other");
    httpd_resp_set_hdr(r, "Location", "/");
    return httpd_resp_send(r, "", 0);
}

static bool token_ok(httpd_req_t *r)
{
    char tok[24];
    /* a closed finding: the token used to be read from the query string, so the device's permanent credential travelled
     * in the URL - into browser history, the address bar, every recording of the request line, and the
     * Referer of anything the page linked to, over plain HTTP on the device's own access point. It is read
     * from a request header now: a header is not part of a URL, is not kept by a browser, and is not carried
     * by a link. There is no fallback to the query string, because a fallback is the defect. */
    /* The second door: a browser cannot set a header on a navigation, so a session established by a one-time code
     * from the device's own screen is accepted here as well. Both doors lead to the same handlers and both are
     * recorded as the authority they are; the header path is unchanged for curl, and a request carrying neither is
     * refused exactly as before. */
    if (httpd_req_get_hdr_value_str(r, "X-Qareen-Token", tok, sizeof tok) != ESP_OK) return session_cookie_ok(r);
    const char *want = hb_netmgr_token();
    /* Q156 closed: with an empty expected token, "?token=" gave a==b==0 and diff==0 - every handler
     * accepted. That state is reachable: a boot where the radio did not come up mints no
     * secrets, and ap_start() retries the driver itself. An empty expected secret is never a
     * match, whatever the request carries. */
    if (!want || !want[0]) return false;
    size_t a = strlen(want), b = strlen(tok);
    unsigned diff = (unsigned)(a != b);
    for (size_t i = 0; i < a && i < b; i++) diff |= (unsigned)(want[i] ^ tok[i]);
    return diff == 0;
}

/* Refusals are counted, not printed one per request. This function is the first thing a
 * request with no session token reaches, and the log is on the same volume as the evidence
 * trail: one line per unauthenticated request forever is a way to fill the card without a
 * token, a gate or an evidence record, and the first thing to fail would be the device's
 * core function (Q124 closed). The first refusal is logged, then at most one summary line a
 * minute carrying how many were suppressed. */
typedef struct { uint32_t total, since_line, logged_ms; } refusal_count_t;

/* Q220 closed: one deny() answered 401 for all of them, so a correct token with the transfer switch off was told
 * its credentials were wrong - and counted in the same total as a wrong token, which is the number the log uses
 * to describe an attack on the access point. Three conditions, three statuses, three counts: a token that did not
 * match is 401 and is the attack count; a token that matched and a thing this device will not do is 403; a
 * request this server cannot read is 400. The prose was always right; the status line is what a client reads. */
static refusal_count_t s_refused_token, s_refused_perm, s_refused_bad, s_refused_body;

static esp_err_t refuse(httpd_req_t *r, const char *status, const char *why, refusal_count_t *c)
{
    c->total++;
    const uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
    if (c->total == 1 || now - c->logged_ms >= 60000u) {
        HB_LOGW("web", "refused: %s (%u refused in total, %u since the last line)",
                why, (unsigned)c->total, (unsigned)c->since_line);
        c->logged_ms = now;
        c->since_line = 0;
    } else {
        c->since_line++;
    }
    httpd_resp_set_status(r, status);
    httpd_resp_sendstr(r, why);
    return ESP_OK;
}

/* The token did not match: the client's credentials are wrong, and this is the count an attack shows up in. */
static esp_err_t deny_token(httpd_req_t *r, const char *why)
{
    return refuse(r, "401 Unauthorized", why, &s_refused_token);
}

/* The token matched and this device will not do it here: the transfer switch is off, or the gate refused.
 * Nothing is wrong with the client's credentials, and saying 401 sent its author to the one thing that is right. */
static esp_err_t deny_perm(httpd_req_t *r, const char *why)
{
    return refuse(r, "403 Forbidden", why, &s_refused_perm);
}

/* A request this server cannot read: a name that is not a name. */
static esp_err_t deny_bad(httpd_req_t *r, const char *why)
{
    return refuse(r, "400 Bad Request", why, &s_refused_bad);
}

/* The one page this server serves without a credential: the form that turns the code on the device's screen into a
 * session. It carries the form and nothing else - no file name, no count, no device state - because it is the only
 * surface an unauthenticated caller can reach, and the smallest such surface is the honest one. check_web_tokens holds
 * it to that: a file name or a count appearing here fails the set. */
static esp_err_t session_form_get(httpd_req_t *r)
{
    static const char form[] =
        "<!doctype html><meta charset=utf-8><title>Qareen</title>"
        "<style>body{background:#080b09;color:#e6f0e4;font:14px ui-monospace,monospace;padding:24px}"
        "input{font:inherit;padding:6px}button{font:inherit;padding:6px 10px}</style>"
        "<h1>Qareen</h1><p>Type the code shown on the device.</p>"
        "<form method=post action=/session><input name=code maxlength=6 size=8 autofocus>"
        "<button type=submit>Open a session</button></form>";
    httpd_resp_set_type(r, "text/html");
    return httpd_resp_send(r, form, (ssize_t)(sizeof form - 1));
}

static esp_err_t index_get(httpd_req_t *r)
{
    if (!token_ok(r)) return deny_token(r, "token required");
    /* a closed finding: the page used to write the token into its own links, so following a link put the credential in
     * the URL. The links are plain paths now and the page says what a client has to send. A browser cannot
     * set a header for a link, so this page is for a client that does; a browser uses /session, which is the one
     * page served without a credential and carries the form and nothing else. The copy loop that expanded TOKEN
     * into the buffer went with the echo, so the buffer arithmetic Q94 fixed is gone rather than left unused. */
    static const char page[] =
        "<!doctype html><meta charset=utf-8><title>Qareen</title>"
        "<style>body{background:#080b09;color:#e6f0e4;font:14px ui-monospace,monospace;padding:24px}"
        "a{color:#b0fc3a}</style><h1>Qareen</h1>"
        "<p>The device token is not in these links. Send it in the <code>X-Qareen-Token</code> header:</p>"
        "<p><code>curl -H 'X-Qareen-Token: ...' http://192.168.4.1/status</code></p>"
        "<p>Status: /status</p><p>Files: /files (only when transfer is enabled)</p>"
        "<p>A browser cannot send that header: open /session and type the code on the device's screen.</p>";
    httpd_resp_set_type(r, "text/html");
    httpd_resp_send(r, page, (ssize_t)(sizeof page - 1));
    return ESP_OK;
}

static esp_err_t status_get(httpd_req_t *r)
{
    if (!token_ok(r)) return deny_token(r, "token required");
    /* N7: four buckets and no total. The register has five states - ABSENT has nine rows - so this object omitted
     * nine rows and the four numbers did not add up to the register, with nothing on the client side to say so. The
     * size goes beside the buckets, so a reader can check the sum.
     *
     * The object is built in hb_web_status.c, which has no ESP-IDF dependency: until a host test could parse the body
     * nothing in the tree read the fifth bucket or the total, and a field with no reader is the decay check_fields
     * exists to stop. The buffer's size is argued there, beside the format it is sized from. */
    char b[384];
    const size_t len = hb_web_status_body(b, sizeof b, hb_sys_state(), hb_netmgr_xfer_enabled() ? 1 : 0);
    if (len == 0)
        return refuse(r, "500 Internal Server Error", "the status body did not fit the buffer it is built in",
                      &s_refused_body);
    httpd_resp_set_type(r, "application/json");
    httpd_resp_send(r, b, (ssize_t)len);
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
// that looks like evidence and is not.
//
// Q164 closed (filed by the auditor as Q221, which it withdrew as a duplicate): this comment used to end "the inbox is also how a signed scope token reaches
// the device, which is why receiving one cannot require a token first" - a rule the
// code does not implement and must not. put_file checks the device token before it
// reads a byte, then the transfer switch, then the name. A token arriving through the
// inbox does not make the inbox anonymous: a device that has been given a token is not
// opened to writes from anyone who can reach the port, and a device with none refuses
// the upload instead of accepting a token from an unauthenticated caller. The comment
// now states the rule the code implements, because the old one told the next maintainer
// to remove the check.
static void inbox_path(char *out, size_t n, const char *leaf)
{
    snprintf(out, n, "%.100s/inbox/%.64s", hb_hal_storage_root(), leaf ? leaf : "");
}


static esp_err_t files_get(httpd_req_t *r)
{
    if (!token_ok(r)) return deny_token(r, "token required");
    if (!hb_netmgr_xfer_enabled()) return deny_perm(r, "file transfer is off on this device");
    /* Q889: the inventory goes through the gate as its own effect. Knowing what exists is the step before taking it,
     * and until this line a token holder could read every capture name on the card with nothing in the chain. */
    {
        const hb_gate_decision_t g = hb_gate_check(HB_EFFECT_CARD_LIST, HB_AUTH_MANAGEMENT_TOKEN);
        if (g != HB_GATE_ALLOW) return deny_perm(r, hb_gate_decision_name(g));
    }
    char dir[192];
    capture_path(dir, sizeof dir, "");
    httpd_resp_set_type(r, "application/json");
    httpd_resp_sendstr_chunk(r, "{\"files\":[");
    DIR *d = opendir(dir);
    bool first = true;
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.' || !hb_store_name_ok(e->d_name)) continue;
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
    if (!token_ok(r)) return deny_token(r, "token required");
    if (!hb_netmgr_xfer_enabled()) return deny_perm(r, "file transfer is off on this device");
    char q[128], name[68];
    if (httpd_req_get_url_query_str(r, q, sizeof q) != ESP_OK ||
        httpd_query_key_value(q, "name", name, sizeof name) != ESP_OK || !hb_store_name_ok(name))
        return deny_bad(r, "bad name");
    /* Q888: the gate, before a byte leaves. A capture leaving the card is an act of the same weight as one
     * arriving, and until this line the page recorded every upload and no download - a token holder could take
     * every capture on the card and the chain said nothing. The authority is the management token, the same
     * credential the upload presents, and the decision is recorded by the gate itself. */
    {
        const hb_gate_decision_t g = hb_gate_check(HB_EFFECT_CARD_READ, HB_AUTH_MANAGEMENT_TOKEN);
        if (g != HB_GATE_ALLOW) return deny_perm(r, hb_gate_decision_name(g));
    }
    char path[256];
    capture_path(path, sizeof path, name);
    FILE *f = fopen(path, "rb");
    if (!f) { httpd_resp_set_status(r, "404 Not Found"); httpd_resp_sendstr(r, "no such capture"); return ESP_OK; }
    httpd_resp_set_type(r, "application/octet-stream");
    char buf[512];
    size_t n;
    size_t sent = 0;
    bool whole = true;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        /* A client that goes away mid-file is a download that did not finish, and the record says so rather than
         * claiming the capture left when half of it did. */
        if (httpd_resp_send_chunk(r, buf, (ssize_t)n) != ESP_OK) { whole = false; break; }
        sent += n;
    }
    fclose(f);
    if (whole) httpd_resp_send_chunk(r, NULL, 0);
    /* The outcome record, shaped like the upload's: what left, how much of it, and the authority that allowed it.
     * A record that did not land is a gap in the chain and the writer logs it; the download is not turned into a
     * failure the client can retry into a duplicate. */
    {
        hb_effect_proof_t proof;
        memset(&proof, 0, sizeof proof);
        char obs[160];
        snprintf(obs, sizeof obs, "capture/%.64s %u bytes, %s", name, (unsigned)sent,
                 whole ? "streamed to the transfer page" : "the client stopped mid-file");
        hb_effect_proof_set(&proof, whole, "authority: management_token", obs);
        (void)hb_effect_record(HB_EFFECT_CARD_READ, 0, "web:capture", whole ? HB_OK : HB_ERR, &proof);
    }
    return ESP_OK;
}

/* The inbox is the one directory a remote client can write to, and it had no cap at all: a
 * token holder could fill the volume with uploads, after which the evidence write's
 * reservation correctly refuses and the device's core function stops. The reservation
 * protects the record from the log; it does not protect the volume from the inbox. */
#define HB_INBOX_MAX_FILES 64u
#define HB_INBOX_MAX_BYTES (8u * 1024u * 1024u)

static void inbox_usage(uint32_t *files, uint64_t *bytes)
{
    *files = 0;
    *bytes = 0;
    char dir[128];
    inbox_path(dir, sizeof dir, "");
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char p[256];
        snprintf(p, sizeof p, "%s/%.64s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        (*files)++;
        *bytes += (uint64_t)st.st_size;
    }
    closedir(d);
}

static esp_err_t put_file(httpd_req_t *r)
{
    if (!token_ok(r)) return deny_token(r, "token required");
    if (!hb_netmgr_xfer_enabled()) return deny_perm(r, "file transfer is off on this device");
    char q[128], name[68];
    if (httpd_req_get_url_query_str(r, q, sizeof q) != ESP_OK ||
        httpd_query_key_value(q, "name", name, sizeof name) != ESP_OK || !hb_store_name_ok(name))
        return deny_bad(r, "bad name");
    /* Q353 closed: a remote write to the card is HB_EFFECT_CARD_WRITE, and the gate decides it now instead of
     * the HTTP path deciding for itself and recording the outcome as if it had been authorised. The
     * authority is the management token: the credential the device shows on its own screen, compared in
     * constant time above. It is the one authority that exists before any scope token does, which is what
     * makes this path work at all - the inbox is where a signed token arrives. The gate writes the
     * authorisation record, and that record names the authority, so a card write the operator's own
     * credential approved cannot later be read as one an engagement approved. */
    {
        const hb_gate_decision_t g = hb_gate_check(HB_EFFECT_CARD_WRITE, HB_AUTH_MANAGEMENT_TOKEN);
        if (g != HB_GATE_ALLOW) return deny_perm(r, hb_gate_decision_name(g));
    }
    if (r->content_len <= 0 || r->content_len > 256 * 1024) {
        httpd_resp_set_status(r, "413 Payload Too Large");
        httpd_resp_sendstr(r, "limit is 256 KB");
        return ESP_OK;
    }
    {
        uint32_t files = 0;
        uint64_t bytes = 0;
        inbox_usage(&files, &bytes);
        if (files >= HB_INBOX_MAX_FILES || bytes + (uint64_t)r->content_len > HB_INBOX_MAX_BYTES) {
            /* Refused, and said out loud: "your transfer was refused, the inbox is full" is
             * information the operator needs, not a silent 507. */
            char msg[128];
            snprintf(msg, sizeof msg, "inbox is full: %u files, %u KB of %u KB - delete files "
                     "on the card before uploading", (unsigned)files,
                     (unsigned)(bytes / 1024u), (unsigned)(HB_INBOX_MAX_BYTES / 1024u));
            httpd_resp_set_status(r, "507 Insufficient Storage");
            httpd_resp_sendstr(r, msg);
            HB_LOGW("web", "upload refused: %s", msg);
            return ESP_OK;
        }
        /* Q160: the file and byte caps bound the inbox; they say nothing about the volume the
         * evidence chain needs. A client that fills the card to the last cluster leaves the
         * chain unable to write the record of what it did - the one writer that must not
         * fail. So the upload is refused while free space is inside the evidence reserve plus
         * the size of this request. */
        uint32_t used_kb = 0, total_kb = 0, free_kb = 0;
        const hb_result_t ur = hb_hal_storage_usage(&used_kb, &total_kb);
        const uint32_t need_kb = (uint32_t)((r->content_len + 1023u) / 1024u) + HB_EVIDENCE_RESERVE_KB;
        /* A8: the guard used to be the condition above it - `== HB_OK && total > used` - so a volume the HAL could not
         * measure skipped the reserve entirely, and the upload that the reserve exists to refuse was the one that got
         * in. A card nobody can measure is not a card with room; the decision is in hb_store_room, where the log's own
         * answer lives too, so the two cannot drift apart again. */
        const hb_room_t room = hb_store_room(ur, used_kb, total_kb, need_kb, &free_kb);
        if (room != HB_ROOM_OK) {
            char msg[128];
            if (room == HB_ROOM_UNMEASURED) {
                snprintf(msg, sizeof msg, "upload refused: the free space on the card could not be measured, "
                         "and the evidence chain keeps %u KB", (unsigned)HB_EVIDENCE_RESERVE_KB);
            } else if (room == HB_ROOM_FULL) {
                /* N3: a full card used to arrive here as "could not be measured" and send the operator looking for a
                 * dead bus. The two are different repairs, so they are different sentences. */
                snprintf(msg, sizeof msg, "upload refused: the card is full (%u KB used of %u KB), and the "
                         "evidence chain keeps %u KB", (unsigned)used_kb, (unsigned)total_kb,
                         (unsigned)HB_EVIDENCE_RESERVE_KB);
            } else {
                snprintf(msg, sizeof msg, "upload refused: %u KB free, this needs %u KB and the "
                         "evidence chain keeps %u KB", (unsigned)free_kb, (unsigned)need_kb,
                         (unsigned)HB_EVIDENCE_RESERVE_KB);
            }
            httpd_resp_set_status(r, "507 Insufficient Storage");
            httpd_resp_sendstr(r, msg);
            HB_LOGW("web", "%s", msg);
            return ESP_OK;
        }
    }
    char dir[128], path[256];
    inbox_path(dir, sizeof dir, "");
    mkdir(dir, 0777);
    inbox_path(path, sizeof path, name);
    /* Temp, checked write, flush, fsync, rename - the shape hb_evidence.c uses.
     * The old code discarded fwrite's return and never flushed, so a volume that
     * filled mid-write left a short file and still answered "stored in inbox" with
     * the request's content_len in the log. The inbox is how a signed scope token
     * reaches the device, so a truncated token was then refused as "signature does
     * not verify", pointing the operator at their signing tool instead of the disk
     * (Q93). */
    char tmp[272];
    snprintf(tmp, sizeof tmp, "%s.part", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) { httpd_resp_set_status(r, "507 Insufficient Storage"); httpd_resp_sendstr(r, "cannot write"); return ESP_OK; }
    char buf[512];
    int left = r->content_len;
    size_t total = 0;
    bool bad = false;
    /* Which step failed, and with what errno: a write that ran out of space and a write that failed for any other
     * reason are two different answers to the person uploading, and the combined `fflush || fsync` this replaces could
     * not tell them apart - nor could it say which of the two steps failed at all (item 41). */
    int step_errno = 0;
    /* Q222: the record of a remote write named the file and its size, never its bytes, and
     * rename replaces silently - so a first write of a scope token and a swapped one were the
     * same record with different timestamps, and when a device refuses everything because the
     * token will not verify, neither the device nor the recipient could say whether the token
     * on the card was the one the station issued. The digest is of the stream as it is written,
     * not of a read-back, and it is streamed because hb_sha256 is one-shot and a 256 KB buffer
     * on a device that reports its low heap is not an option. */
    /* Q378 closed: the digest used to be computed here, in a conditional, and the record was made either way: a start that
     * failed left a card write recorded as proved with an empty digest and nothing saying the digest was missing. The
     * digest is now one function over the file that was just written (hb_crypto_file_sha256), and an upload whose
     * digest cannot be taken is refused - there is no branch left in which the record is made without one. */
    while (left > 0) {
        const int want = left < (int)sizeof buf ? left : (int)sizeof buf;
        const int got = httpd_req_recv(r, buf, (size_t)want);
        if (got <= 0) { bad = true; break; }
        const size_t w = fwrite(buf, 1, (size_t)got, f);
        if (w != (size_t)got) { bad = true; step_errno = errno; break; }
        total += w;
        left -= got;
    }
    if (!bad && fflush(f) != 0) { bad = true; step_errno = errno; }
    /* The sync is its own step and says so: item 41 is that FAT gives no directory fsync, and a combined
     * `fflush(f) != 0 || fsync(fileno(f)) != 0` cannot say which of the two failed when one does. */
    if (!bad && fsync(fileno(f)) != 0) { bad = true; step_errno = errno; }
    int close_errno = 0;
    if (fclose(f) != 0) close_errno = errno;
    if (!bad && close_errno) { bad = true; step_errno = close_errno; }
    if (!bad && total != (size_t)r->content_len) bad = true;
    /* Q378 closed: the digest is part of what the upload is, not a decoration added afterwards: the station compares it with
     * the token it issued. A file whose digest cannot be taken is not stored, so no record can be made without one. */
    char filehex[65] = "";
    if (!bad && hb_crypto_file_sha256(tmp, filehex) != HB_OK) bad = true;
    if (!bad && rename(tmp, path) != 0) { bad = true; step_errno = errno; }
    /* The bytes are durable but the name is not until the directory is synced - the same
     * gap hb_cap_write fixed next to this instead of on it (Q122). Best effort: FAT on
     * this part may refuse, and a refused fsync is logged rather than turned into a
     * failure the caller cannot act on. */
    if (!bad) hb_store_sync_dir(path);
    /* Q353 closed: the gate allowed this write above, under the management token. This is the outcome record -
     * what was written, its digest, and whether it landed - and its proof names the authority so the two
     * records of one action agree. */
    if (!bad) {
        hb_effect_proof_t proof;
        memset(&proof, 0, sizeof proof);
        char obs[160];
        snprintf(obs, sizeof obs, "inbox/%.64s %u bytes, renamed into place", name, (unsigned)total);
        hb_effect_proof_set(&proof, true, "authority: management_token", obs);
        snprintf(proof.digest, sizeof proof.digest, "%s", filehex);
        /* A9: the file is already stored, and the response is about the file. A record that did not land is a
         * gap in the chain and the writer logs it; the upload does not become a failure the client can retry
         * into a duplicate. */
        (void)hb_effect_record(HB_EFFECT_CARD_WRITE, 0, "web:inbox", HB_OK, &proof);
    }
    if (bad) {
        remove(tmp);
        /* A card that filled mid-write is not the same failure as a write that failed, and the person holding the
         * phone is the one who has to act: the first is answered by deleting something on the card, the second by
         * looking at the device. The volume is measured again here because the one that matters is the free space at
         * the moment of failure, not the space the guard saw before the first byte. The finding names the capture and
         * that number, so the chain holds the same sentence the client was given. */
        uint32_t fu = 0, ft = 0, ffree = 0;
        const hb_result_t fur = hb_hal_storage_usage(&fu, &ft);
        const hb_room_t froom = hb_store_room(fur, fu, ft,
                                              (uint32_t)((r->content_len + 1023u) / 1024u), &ffree);
        if (hb_store_out_of_space(step_errno, froom)) {
            hb_effect_proof_t fproof;
            memset(&fproof, 0, sizeof fproof);
            char fobs[160];
            snprintf(fobs, sizeof fobs, "inbox/%.64s not stored: the card filled during the write, %u KB free, "
                     "this needed %u KB", name, (unsigned)ffree, (unsigned)((r->content_len + 1023u) / 1024u));
            hb_effect_proof_set(&fproof, false, "authority: management_token", fobs);
            (void)hb_effect_record(HB_EFFECT_CARD_WRITE, 0, "web:inbox", HB_ERR, &fproof);
            HB_LOGE("web", "%s", fobs);
            httpd_resp_set_status(r, "507 Insufficient Storage");
            httpd_resp_sendstr(r, "not stored: the card filled during the write\n");
            return ESP_OK;
        }
        HB_LOGE("web", "inbox/%s not stored: %u of %d bytes", name, (unsigned)total, (int)r->content_len);
        httpd_resp_set_status(r, "507 Insufficient Storage");
        httpd_resp_sendstr(r, "not stored\n");
        return ESP_OK;
    }
    HB_LOGI("web", "stored inbox/%s (%u bytes written)", name, (unsigned)total);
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
    /* The browser's door: one code, minted here and shown on the device's own files page. It is not logged - a code in
     * a log is a code anyone reading the log can use - and it dies after two minutes or one use, whichever is first. */
    (void)hb_session_code_new((uint32_t)(esp_timer_get_time() / 1000));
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
    static const httpd_uri_t u_session = { .uri = "/session", .method = HTTP_POST, .handler = session_post };
    static const httpd_uri_t u_form = { .uri = "/session", .method = HTTP_GET, .handler = session_form_get };
    httpd_register_uri_handler(s_srv, &u_session);
    httpd_register_uri_handler(s_srv, &u_form);
    HB_LOGI("web", "http on, token required, transfer %s", hb_netmgr_xfer_enabled() ? "on" : "off");
    return HB_OK;
}

void hb_web_stop(void)
{
    if (!s_srv) return;
    httpd_stop(s_srv);
    s_srv = NULL;
    /* A server that stops drops its sessions and its code: a session that outlived the door it came through would be a
     * credential with no owner, and the next start mints a fresh code for the screen anyway. */
    hb_session_clear();
}

bool hb_web_running(void) { return s_srv != NULL; }
