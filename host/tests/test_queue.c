// deps: ../../host/port/rtos_host.c
// The host's FreeRTOS queue, measured rather than assumed.
//
// The queue exists so suites above it can test code that moves events between two functions. A
// stub that accepts and discards would let every one of those tests pass while nothing moved, so
// this suite holds the implementation to what a queue is: items come out in the order they went
// in, the bytes are the bytes, a full queue refuses, an empty one refuses, and the count says how
// many are waiting.
//
// What it cannot show: blocking. With no scheduler, a receive on an empty queue returns rather than
// waiting, and no check here pretends otherwise.
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static int failures, checks;
static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

typedef struct { uint32_t id; char name[12]; } ev_t;

int main(void)
{
    QueueHandle_t q = xQueueCreate(3, sizeof(ev_t));
    check("a queue is created", q != NULL);

    ev_t a = { 1, "one" }, b = { 2, "two" }, c = { 3, "three" }, d = { 4, "four" };
    check("the first send is accepted", xQueueSend(q, &a, 0) == pdPASS);
    check("the second send is accepted", xQueueSend(q, &b, 0) == pdPASS);
    check("the third send is accepted", xQueueSend(q, &c, 0) == pdPASS);
    check("a send into a full queue is refused", xQueueSend(q, &d, 0) == pdFALSE);
    check("the count says three", uxQueueMessagesWaiting(q) == 3);

    ev_t out;
    memset(&out, 0, sizeof out);
    check("the first receive succeeds", xQueueReceive(q, &out, 0) == pdPASS);
    check("the first item comes out first", out.id == 1 && strcmp(out.name, "one") == 0);
    check("the second receive succeeds", xQueueReceive(q, &out, 0) == pdPASS);
    check("the second item comes out second", out.id == 2 && strcmp(out.name, "two") == 0);
    check("the count says one", uxQueueMessagesWaiting(q) == 1);

    check("a send after a receive is accepted", xQueueSend(q, &d, 0) == pdPASS);
    check("the third item comes out third", xQueueReceive(q, &out, 0) == pdPASS && out.id == 3);
    check("the fourth item carries its own bytes",
          xQueueReceive(q, &out, 0) == pdPASS && out.id == 4 && strcmp(out.name, "four") == 0);
    check("an empty queue refuses a receive", xQueueReceive(q, &out, 0) == pdFALSE);

    QueueHandle_t one = xQueueCreate(1, sizeof(uint32_t));
    uint32_t v = 7, got = 0;
    check("a one-slot queue takes one", xQueueSend(one, &v, 0) == pdPASS);
    check("and refuses the second", xQueueSend(one, &v, 0) == pdFALSE);
    check("and gives the value back", xQueueReceive(one, &got, 0) == pdPASS && got == 7);

    check("a zero-length queue is refused", xQueueCreate(0, sizeof(uint32_t)) == NULL);

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
