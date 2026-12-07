/* The few platform symbols the core sources touch, for suites that test a rule rather than a
 * device. Not a suite: it is linked into the tests that need it.
 *
 * Q203: hb_log.c grew a storage-usage call and a mutex, so every suite that linked it stopped
 * building - and because the runner aborted at the first suite that did not build, four of
 * them sat unrun while the gate printed a number that looked like coverage. */
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include "hb_types.h"
#include "hb_scope.h"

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
const char *hb_hal_storage_root(void)
{
    const char *r = getenv("HB_CARD_ROOT");
    return (r && r[0]) ? r : "/tmp/hb-tests-card";
}
bool hb_hal_storage_mounted(void) { return true; }
hb_result_t hb_hal_storage_usage(uint32_t *u, uint32_t *t)
{
    if (u) *u = 1300000;
    if (t) *t = 3900000;
    return HB_OK;
}

/* Inputs, not logic (Q197). The clock and the scope are what a test supplies; the record
 * writer, the chain and the config are the logic under test and are linked for real. */
int64_t hb_time_unix(void) { return 1765000000; }
const char *hb_time_source_str(void) { return "stub"; }
const hb_scope_t *hb_scope_current(void)
{
    static hb_scope_t s;
    snprintf(s.id, sizeof s.id, "%s", "SCOPE-STUB");
    return &s;
}

/* hb_config is NVS on the device, and NVS is not host code. The evidence writer reads the case
 * id from it once at init; the suite sets the case directly, so the store is an input here. */
hb_result_t hb_config_get_str(const char *k, char *out, size_t n, const char *def)
{
    (void)k;
    snprintf(out, n, "%s", def ? def : "");
    return HB_OK;
}
hb_result_t hb_config_set_str(const char *k, const char *v) { (void)k; (void)v; return HB_OK; }
