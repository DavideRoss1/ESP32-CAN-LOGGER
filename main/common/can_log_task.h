#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

typedef struct {
    QueueHandle_t can_queue;
    TaskHandle_t main_handle;
} can_log_task_params_t;

/// Enqueue the end marker after both receivers stop producing frames.
void can_log_finish(QueueHandle_t can_queue);

/// Drain the FIFO, close the CSV, and notify the capture task before exiting.
void CAN_LOG_TASK(void *pvParameters);
