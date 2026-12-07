#pragma once
#include "freertos/FreeRTOS.h"

// The host build has no FreeRTOS: these three are implemented by whichever host
// binary links the code that takes a lock (the render harness in host/render,
// the tests in host/tests). Declaring them here is what keeps the callers free of
// an implicit declaration on the host build.
SemaphoreHandle_t xSemaphoreCreateMutex(void);
int xSemaphoreTake(SemaphoreHandle_t s, uint32_t ticks);
int xSemaphoreGive(SemaphoreHandle_t s);
