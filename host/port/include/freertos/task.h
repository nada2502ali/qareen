#pragma once
#include "freertos/FreeRTOS.h"
#include <stdbool.h>

BaseType_t xTaskCreate(TaskFunction_t fn, const char *name, uint32_t stack, void *arg,
                       UBaseType_t prio, TaskHandle_t *handle);
void vTaskDelete(TaskHandle_t t);

/* The pump: tasks are recorded by xTaskCreate and run here, where a test asks for them. The bound
 * is the point - a body that never returns is reported as not done with the count it reached, so a
 * suite goes red rather than spinning. */
typedef struct { unsigned dispatches; unsigned bodies; bool not_done; } hb_rtos_pump_t;
hb_rtos_pump_t hb_rtos_pump(unsigned max_dispatches);
unsigned hb_rtos_pending(void);
void hb_rtos_reset(void);
