#pragma once
#include "freertos/FreeRTOS.h"

QueueHandle_t xQueueCreate(UBaseType_t len, UBaseType_t item_size);
void vQueueDelete(QueueHandle_t q);
BaseType_t xQueueSend(QueueHandle_t q, const void *item, uint32_t ticks);
BaseType_t xQueueReceive(QueueHandle_t q, void *out, uint32_t ticks);
UBaseType_t uxQueueMessagesWaiting(QueueHandle_t q);
