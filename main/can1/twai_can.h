#pragma once

#include "esp_twai.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

/// Create the on-chip TWAI node and register its RX callback with the shared FIFO.
void twai_can_init(QueueHandle_t can_queue, twai_node_handle_t *node_handle);

/// Enable the node for capture.
void twai_can_enable(twai_node_handle_t node_handle);

/// Disable the node to stop reception.
void twai_can_disable(twai_node_handle_t node_handle);
