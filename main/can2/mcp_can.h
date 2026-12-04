#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

typedef struct {
    QueueHandle_t can_queue;
    TaskHandle_t main_handle;
} mcp_can_rx_task_params_t;

void mcp_can_rx_task(void *pvParameters);

// Test iniziale della comunicazione SPI con MCP2515
esp_err_t mcp_can_test_spi(
    int miso_gpio,
    int mosi_gpio,
    int sclk_gpio,
    int cs_gpio
);

esp_err_t mcp_can_set_bitrate(void); 

esp_err_t mcp_can_set_normal_mode(void);
