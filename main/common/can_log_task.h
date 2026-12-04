#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

typedef struct {
    QueueHandle_t can_queue;
    TaskHandle_t main_handle;
} can_log_task_params_t;

void can_log_finish(QueueHandle_t can_queue);
void CAN_LOG_TASK(void *pvParameters);
