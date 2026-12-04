#pragma once

#include "esp_twai.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

void twai_can_init(QueueHandle_t can_queue, twai_node_handle_t *node_handle);
void twai_can_enable(twai_node_handle_t node_handle);
void twai_can_disable(twai_node_handle_t node_handle);
