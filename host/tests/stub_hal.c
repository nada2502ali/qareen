/* The few platform symbols the core sources touch, for suites that test a rule rather than a
 * device. Not a suite: it is linked into the tests that need it.
 *
 * Q203: hb_log.c grew a storage-usage call and a mutex, so every suite that linked it stopped
 * building - and because the runner aborted at the first suite that did not build, four of
 * them sat unrun while the gate printed a number that looked like coverage. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include "hb_types.h"
#include "hb_scope.h"
#include "hb_config.h"
#include "hb_hal.h"

/* The handle is a void pointer here rather than SemaphoreHandle_t: this file does not include
 * the FreeRTOS headers, and C checks these against their declarations only at the call site,
 * which is hb_log.c's, where the real type is in scope. */
/* Weak, so a suite that carries its own semaphore stubs keeps them: test_log.c does, and two
 * strong definitions is a link error rather than a merge. */
__attribute__((weak)) void *xSemaphoreCreateMutex(void) { return (void *)1; }
__attribute__((weak)) int xSemaphoreTake(void *m, uint32_t t) { (void)m; (void)t; return 1; }
__attribute__((weak)) int xSemaphoreGive(void *m) { (void)m; return 1; }

/* The card root is the test's own directory when it sets one, so a suite can create and remove
 * a card without touching another suite's files. */
/* Q22 closed: a card that is present and refuses a write. Before this the stub could report only no card or a
 * full one, and both are refused before the writer is reached, so the authorisation-record branch in
 * hb_app.c had never run in any suite or on the host. The root is pointed at a path whose parent is a
 * character device, so mkdir and fopen under it fail with ENOTDIR - a real failure of a real call, not
 * a stub returning a fake error - while mounted() still answers true and the size still reports room.
 * stub_storage_fail_write() says it in C; HB_STORAGE_FAIL=write says it from the environment, so a
 * render or a probe can enter the same state. */
static bool s_fail_write;
void stub_storage_fail_write(bool on) { s_fail_write = on; }
const char *hb_hal_storage_root(void)
{
    const char *fail = getenv("HB_STORAGE_FAIL");
    if (s_fail_write || (fail && strcmp(fail, "write") == 0)) { return "/dev/null/hb-card-unwritable"; }
    const char *r = getenv("HB_CARD_ROOT");
    return (r && r[0]) ? r : "/tmp/hb-tests-card";
}
/* Q212 closed: fixed at "mounted, 1.3 of 3.9 GB" these two made the Q125 reserve refusal unreachable in
 * any suite. Settable, so a test can ask for a full card; the default is a card with room. What
 * observes the failure: hb_evidence_write refuses with its "needs N KB, M KB free" line. */
static bool s_mounted = true;
static uint32_t s_used_kb = 1300000, s_total_kb = 3900000;
void stub_storage_set(bool mounted, uint32_t used_kb, uint32_t total_kb)
{
    s_mounted = mounted;
    s_used_kb = used_kb;
    s_total_kb = total_kb;
}
/* Q223: the measurement itself fails on a device - no card, a bus that will not answer - and the gate
 * records -1 for that. Returning HB_OK unconditionally made the branch unreachable in every suite:
 * free_kb was 2600000 in every record any test ever wrote, and the test that claims to check -1 could
 * not. What observes the failure: hb_gate_free_kb() returns -1 and test_gate asserts the record says
 * "free_kb":-1; hb_evidence_write refuses with its "needs N KB, M KB free" line. */
static hb_result_t s_usage_rc = HB_OK;
void stub_storage_usage_rc(hb_result_t rc) { s_usage_rc = rc; }
/* The unit id a host test sees. Set by a test that wants two different units; the default is a real
 * twelve-hex id so a record written here looks like a record written on a device. */
static const char *s_stub_unit = "QR-0123456789AB";
void hb_stub_set_unit_id(const char *id) { s_stub_unit = id ? id : "QR-UNASSIGNED"; }
const char *hb_hal_unit_id(void) { return s_stub_unit; }
bool hb_hal_storage_mounted(void) { return s_mounted; }
/* The mount state, from the same flag as the two answers above: a stub that reported "mounted" to one call and "absent"
 * to another would let a suite pass over a card that exists for one line and not the next. It was missing entirely
 * until hb_card.c asked for it, and the three suites that compile hb_console.c failed to link - a source added to the
 * build and not to the stub is the same defect as a source added to the device and not the host. */
hb_storage_state_t hb_hal_storage_state(void)
{
    return s_mounted ? HB_STORAGE_MOUNTED : HB_STORAGE_ABSENT;
}
hb_result_t hb_hal_storage_usage(uint32_t *u, uint32_t *t)
{
    if (s_usage_rc != HB_OK) {
        if (u) *u = 0;
        if (t) *t = 0;
        return s_usage_rc;
    }
    if (u) *u = s_used_kb;
    if (t) *t = s_total_kb;
    return HB_OK;
}

/* Inputs, not logic (Q197). The clock and the scope are what a test supplies; the record
 * writer, the chain and the config are the logic under test and are linked for real. */
int64_t hb_time_unix(void) { return 1765000000; }
const char *hb_time_source_str(void) { return "stub"; }
/* Weak: a suite that links the real hb_scope.c (test_scope) must get the real one, and the suites
 * that only need a scope to exist keep this one. Same reason the mutex stubs above are weak. */
__attribute__((weak)) const hb_scope_t *hb_scope_current(void)
{
    static hb_scope_t s;
    snprintf(s.id, sizeof s.id, "%s", "SCOPE-STUB");
    return &s;
}

/* hb_config is NVS on the device, and NVS is not host code: a table is the input here, not the
 * logic. It used to return the default for every key and drop every write, which meant the one
 * piece of code that detects a rollback - the record count kept outside the case directory,
 * compared against the chain on the card (Q134, Q207) - had never run on the host. A stub that
 * cannot remember anything cannot exercise a comparison. */
#define STUB_CFG_SLOTS 24
/* Q285 closed: v was 32 bytes, and the device lock's PIN hash is 64 hex characters. The stub
 * truncated it, so hb_lock_verify saw a hash of the wrong length and refused every PIN -
 * the lockout path had never run on the host because no suite could get past the read.
 * The field is the size of the longest value any caller stores, not the shortest that
 * happened to work. */
/* 2048, not 128: a real public key PEM is ~450 bytes, so a 128-byte store meant no suite could hold
 * one and the trust store's write path was never exercised at true length. The limit is still a limit
 * (NVS strings are 4000), and the suite keeps a row that offers a key past it. */
static struct { char k[48]; char v[2048]; bool used; } s_cfg[STUB_CFG_SLOTS];

/* A4: a store that never came up, which the lock has to be able to tell from a device with no PIN. It mirrors
 * hb_config.c: with a default the getter still answers HB_OK, so readiness is the only thing that can answer. */
static bool s_cfg_ready = true;
void stub_config_set_ready(bool ready) { s_cfg_ready = ready; }
bool hb_config_ready(void) { return s_cfg_ready; }

hb_result_t hb_config_get_str(const char *k, char *out, size_t n, const char *def)
{
    if (!s_cfg_ready) { snprintf(out, n, "%s", def ? def : ""); return def ? HB_OK : HB_ERR_STATE; }
    for (int i = 0; i < STUB_CFG_SLOTS; i++)
        if (s_cfg[i].used && strcmp(s_cfg[i].k, k) == 0) { snprintf(out, n, "%s", s_cfg[i].v); return HB_OK; }
    snprintf(out, n, "%s", def ? def : "");
    return HB_OK;
}

/* Q210 closed needs a card whose count outside it is gone, which on the device is NVS erased. This is
 * the test's way of doing that; it is a stub helper, not a product function. */
void stub_config_erase(void)
{
    for (int i = 0; i < STUB_CFG_SLOTS; i++) s_cfg[i].used = false;
}

/* Q315: the lock keeps its try count, its round and the wait left in the config, and the config
 * here is the same slot table, so a suite can reboot the module (hb_lock_init) and read back what
 * the device would have kept. */
/* Q373 closed/Q386 closed: the same table answers for the boolean keys, so a suite can watch a switch that has to
 * survive a restart. */
bool hb_config_get_bool(const char *k, bool def)
{
    char v[8];
    if (hb_config_get_str(k, v, sizeof v, "") != HB_OK || !v[0]) return def;
    return v[0] != '0';
}

/* Q373 closed/Q386 closed: a store that accepts the call and keeps nothing. Not the same fault as a refused write -
 * stub_config_fail_set_str_at covers that - and it is the one a proof of the write cannot see unless it
 * reads the destination back. */
static bool s_drop_writes;
void stub_config_drop_writes(bool on) { s_drop_writes = on; }

/* The 18 Dec audit, item 11: the fault is not "the store keeps nothing", it is "the store kept the first write and
 * dropped a later one" - a partition that filled after the key landed. A store that drops every write cannot show
 * it, because then the first write fails too and the old single read-back refused for the wrong reason. This drops
 * one named key's writes and answers HB_OK, which is the shape a four-key write has to survive. */
static char s_drop_key[32];
void stub_config_drop_writes_for(const char *key)
{
    snprintf(s_drop_key, sizeof s_drop_key, "%s", key ? key : "");
}

int32_t hb_config_get_i32(const char *k, int32_t def)
{
    char v[128];
    if (hb_config_get_str(k, v, sizeof v, "") != HB_OK || !v[0]) return def;
    return (int32_t)strtol(v, NULL, 10);
}

/* Q320 closed: a suite that cannot make the config write fail cannot see a discarded return. This fails
 * the Nth set_i32 call (1-based) and nothing else, so a test can fail the third of three and check
 * that the first two still landed. */
int stub_config_fail_set_i32_at;
static int s_set_i32_calls;

hb_result_t hb_config_set_i32(const char *k, int32_t val)
{
    char v[16];
    if (stub_config_fail_set_i32_at && ++s_set_i32_calls == stub_config_fail_set_i32_at)
        return HB_ERR_NOMEM;
    snprintf(v, sizeof v, "%d", (int)val);
    return hb_config_set_str(k, v);
}

/* Q375 closed: a suite that cannot make a string write fail cannot see a discarded return, the same reason
 * stub_config_fail_set_i32_at exists. Fails the Nth set_str call (1-based) and nothing else. */
int stub_config_fail_set_str_at;
static int s_set_str_calls;

/* Q375 closed: the counter above is monotonic across the whole suite, so "fail the first call" only works before any
 * other write has happened. This asks for the next one, wherever in the suite it is called. */
void stub_config_fail_set_str_next(void)
{
    stub_config_fail_set_str_at = s_set_str_calls + 1;
}

hb_result_t hb_config_set_str(const char *k, const char *v)
{
    if (stub_config_fail_set_str_at && ++s_set_str_calls == stub_config_fail_set_str_at)
        return HB_ERR_NOMEM;
    if (s_drop_writes) return HB_OK;
    if (s_drop_key[0] && k && strcmp(s_drop_key, k) == 0) return HB_OK;
    for (int i = 0; i < STUB_CFG_SLOTS; i++)
        if (s_cfg[i].used && strcmp(s_cfg[i].k, k) == 0) { snprintf(s_cfg[i].v, sizeof s_cfg[i].v, "%s", v); return HB_OK; }
    for (int i = 0; i < STUB_CFG_SLOTS; i++)
        if (!s_cfg[i].used) {
            snprintf(s_cfg[i].k, sizeof s_cfg[i].k, "%s", k);
            snprintf(s_cfg[i].v, sizeof s_cfg[i].v, "%s", v);
            s_cfg[i].used = true;
            return HB_OK;
        }
    return HB_ERR_NOMEM;
}

hb_result_t hb_config_set_bool(const char *k, bool v) { return hb_config_set_str(k, v ? "1" : "0"); }

/* The board profile asks the HAL whether this board has PSRAM, and a suite that links the profile module has to answer.
 * False and 0 is the honest answer for a host that has none: the profile then reports the board's declared PSRAM as not
 * present, which is what the render harness already tells it. Stubbing here rather than leaving the profile module out
 * keeps the real profile code in the suite - the widget's question is answered by the code that ships, not by a stub. */
bool hb_hal_board_psram_present(void) { return false; }
uint32_t hb_hal_board_psram_total_kb(void) { return 0; }
