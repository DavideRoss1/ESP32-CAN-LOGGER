#include "twai_can.h"

#include "can_message.h"
#include "can_stats.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_twai_onchip.h"

/* Runs in ISR context. Returns true if FreeRTOS should yield after the ISR. */
static bool twai_rx_cb(twai_node_handle_t handle, const twai_rx_done_event_data_t *edata,
                       void *user_ctx)
{
    QueueHandle_t can_queue = (QueueHandle_t)user_ctx;
    uint8_t recv_buff[8];
    twai_frame_t rx_frame = {
        .buffer = recv_buff,
        .buffer_len = sizeof(recv_buff),
    };

    if (twai_node_receive_from_isr(handle, &rx_frame) == ESP_OK) {
        CAN_Message msg = {.channel = 1};
        msg.id = rx_frame.header.id;
        msg.dlc = rx_frame.header.dlc;

        for (int i = 0; i < msg.dlc && i < 8; i++) {
            msg.data[i] = recv_buff[i];
        }

        // Enqueue without blocking and count queue-full drops.
        BaseType_t task_woken = pdFALSE;
        const bool queued = xQueueSendFromISR(can_queue, &msg, &task_woken) == pdTRUE;
        UBaseType_t queue_used;
        if (queued) {
            queue_used = uxQueueMessagesWaitingFromISR(can_queue);
        } else {
            queue_used = 0;
        }
        can_stats_record_rx(1, queued, queue_used);
        return task_woken == pdTRUE;
    }

    can_stats_record_rx_error(1);
    return false;
}

void twai_can_init(QueueHandle_t can_queue, twai_node_handle_t *node_handle)
{
    twai_onchip_node_config_t node_config = {
        .io_cfg.tx = 47,
        .io_cfg.rx = 48,
        .bit_timing.bitrate = 250000,
        .tx_queue_depth = 5,
    };
    ESP_ERROR_CHECK(twai_new_node_onchip(&node_config, node_handle));
    ESP_LOGI("twai", "nodo twai creato");

    twai_event_callbacks_t user_cbs = {
        .on_rx_done = twai_rx_cb,
    };
    ESP_ERROR_CHECK(twai_node_register_event_callbacks(*node_handle, &user_cbs, can_queue));
}

void twai_can_enable(twai_node_handle_t node_handle)
{
    ESP_ERROR_CHECK(twai_node_enable(node_handle));
    ESP_LOGI("TWAI", "Nodo abilitato");
}

void twai_can_disable(twai_node_handle_t node_handle)
{
    ESP_ERROR_CHECK(twai_node_disable(node_handle));
}
