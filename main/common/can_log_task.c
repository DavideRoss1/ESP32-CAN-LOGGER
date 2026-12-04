#include "can_log_task.h"

#include "can_stats.h"
#include "sd_logger.h"

void can_log_finish(QueueHandle_t can_queue)
{
    // Canale zero riservato alla fine sessione, dopo l'arresto dei produttori.
    const CAN_Message end = {0};
    xQueueSend(can_queue, &end, portMAX_DELAY);
}

void CAN_LOG_TASK(void *pvParameters)
{
    const can_log_task_params_t *params = pvParameters;
    QueueHandle_t can_queue = params->can_queue;
    TaskHandle_t main_handle = params->main_handle;

    CAN_Message msg;
    while (xQueueReceive(can_queue, &msg, portMAX_DELAY) == pdTRUE && msg.channel != 0) {
        can_stats_record_sd(msg.channel, sd_write_log(&msg) == ESP_OK);
    }

    //avviso il main che ho finito di scrivere sulla sd
    xTaskNotifyGive(main_handle);
    vTaskDelete(NULL);
}
