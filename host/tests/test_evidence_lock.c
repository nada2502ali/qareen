// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto pthread
// defines: -DHB_SEAL_TEST_KEY
// Q331: two writers forked the chain.
//
// hb_evidence_write() had no lock. Two tasks inside it at once both read the chain head, both
// appended a record over it, and chain_save() wrote the later one: one record orphaned, the next
// verify reporting a break no card damage explains. This suite calls the real writer from N
// threads against a card in /tmp and asserts three things a reader can check: the writer's own
// in-flight peak never passed one, every record that was accepted is in the chain exactly once,
// and the chain verifies end to end - no fork.
//
// The FreeRTOS port here is a real pthread mutex, not the host stub that returns pdTRUE
// unconditionally, so the lock is exercised; the atomic counter is the assertion, because it
// holds whatever the port does.
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include "hb_evidence.h"
#include "hb_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static int s_pass, s_fail;
static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

/* The port: a real mutex, taken without waiting, which is what the writer asks for. */
static pthread_mutex_t s_m = PTHREAD_MUTEX_INITIALIZER;
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)&s_m; }
int xSemaphoreTake(SemaphoreHandle_t s, uint32_t ticks)
{
    (void)ticks;
    return pthread_mutex_trylock((pthread_mutex_t *)s) == 0 ? pdTRUE : 0;
}
int xSemaphoreGive(SemaphoreHandle_t s) { pthread_mutex_unlock((pthread_mutex_t *)s); return pdTRUE; }

#define WRITERS 8
/* A deadline, not a try count. Eight writers share one lock, so seven of them are retrying almost all
 * the time; a 400-try budget is roughly 0.8 s of wall clock, and under an unlucky scheduler two writers
 * spent all of it on HB_ERR_BUSY and the suite reported "every writer got its record in" as failed
 * while the write path was fine. Measured at 6bd387ad: 1 run in 60 failed that way, 6 of 8 writers
 * accepted, the chain verifying the 6 records it had and the in-flight peak still 1. The property this
 * suite exists for is the peak; a slow machine must not turn it red, and a deadline still ends a hang. */
#define WAIT_S  20

static int s_accepted[WRITERS];
static int s_refused[WRITERS];

static void *writer(void *arg)
{
    const long id = (long)arg;
    char body[96];
    snprintf(body, sizeof body, "record from writer %ld, %d bytes of it\n", id, 40);
    const time_t deadline = time(NULL) + WAIT_S;
    while (time(NULL) < deadline) {
        const hb_result_t r = hb_evidence_write("concurrent.txt", body, strlen(body), "test", NULL, 0);
        if (r == HB_OK) { s_accepted[id]++; return NULL; }
        if (r == HB_ERR_ALREADY_RECORDED) { s_accepted[id]++; return NULL; }
        if (r == HB_ERR_BUSY) { s_refused[id]++; usleep(2000); continue; }
        printf("FAIL writer %ld got %d\n", id, (int)r);
        s_fail++;
        return NULL;
    }
    /* The deadline is the failure the budget used to be: a writer that never got in is a real one. */
    printf("FAIL writer %ld never got its record in within %d s\n", id, WAIT_S);
    s_fail++;
    return NULL;
}

/* A reader sampling the counter while the writers run. This is the assertion that fails on the
 * writer with no guard: two inside at once, and the sample sees 2. */
static volatile int s_stop;
static void *observer(void *arg)
{
    (void)arg;
    while (!s_stop) {
        const int n = hb_evidence_in_flight();
        if (n > 1) { printf("FAIL observer saw %d writers in flight\n", n); s_fail++; }
        usleep(50);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    const bool seq = argc > 1 && !strcmp(argv[1], "seq");
    const char *root = "/tmp/hb-evidence-lock";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    check("init", hb_evidence_init() == HB_OK, true);
    check("a case begins", hb_evidence_case_begin("CASE-9101", "concurrency") == HB_OK, true);

    if (seq) {
        for (long i = 0; i < WRITERS; i++) writer((void *)i);
    } else {
        pthread_t obs, th[WRITERS];
        pthread_create(&obs, NULL, observer, NULL);
        for (long i = 0; i < WRITERS; i++) pthread_create(&th[i], NULL, writer, (void *)i);
        for (int i = 0; i < WRITERS; i++) pthread_join(th[i], NULL);
        s_stop = 1;
        pthread_join(obs, NULL);
    }

    int total = 0, busy = 0;
    for (int i = 0; i < WRITERS; i++) { total += s_accepted[i]; busy += s_refused[i]; }
    printf("writers: %d accepted, %d refused with HB_ERR_BUSY\n", total, busy);
    check("every writer got its record in", total == WRITERS, true);

    /* The peak is the whole point: one writer inside at a time, on every path. */
    printf("in-flight peak: %d\n", hb_evidence_in_flight_peak());
    check("never two writers inside", hb_evidence_in_flight_peak() == 1, true);
    printf("in flight after joins (signed): %d\n", hb_evidence_in_flight());
    check("nothing left in flight", hb_evidence_in_flight() == 0, true);

    /* The chain: every accepted record once, and it verifies - a fork fails here. */
    check("the chain holds every record", hb_evidence_count() == (size_t)total, true);
    char why[256] = "";
    const hb_result_t v = hb_evidence_verify(why, sizeof why);
    printf("verify said: %s\n", why);
    /* A card with no signed head checkpoint is reported as exactly that: the records agree with
     * each other, and nothing says this device wrote them. What must not appear is a disagreement
     * between records - that is the fork. */
    const bool agrees = v == HB_OK || strstr(why, "no signed head") != NULL;
    check("the records agree and nothing forked", agrees, true);

    printf("test_evidence_lock: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
