#pragma once
#include "hb_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

typedef struct {
    char name[16];
    TaskHandle_t handle;
    volatile bool cancel;
    volatile bool running;
    volatile uint8_t progress;   // 0..100, shown in the activity panel
} hb_task_t;

hb_result_t hb_task_start(hb_task_t *t, const char *name, void (*fn)(void *), void *arg,
                          uint32_t stack, int prio);
void hb_task_cancel(hb_task_t *t);
bool hb_task_should_stop(hb_task_t *t);
void hb_task_finish(hb_task_t *t);
