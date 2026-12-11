#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

typedef struct {
    QueueHandle_t can_queue;
    TaskHandle_t main_handle;
} mcp_can_rx_task_params_t;

/// Poll CAN2 over SPI and enqueue frames until a stop notification arrives.
void mcp_can_rx_task(void *pvParameters);

/// Initialize SPI, probe CANSTAT, and verify Configuration mode after reset.
esp_err_t mcp_can_test_spi(int miso_gpio, int mosi_gpio, int sclk_gpio, int cs_gpio);

/// Set 250 kbit/s for the 8 MHz oscillator and verify the timing registers.
esp_err_t mcp_can_set_bitrate(void);

/// Enter Normal mode and confirm the operating mode in CANSTAT.
esp_err_t mcp_can_set_normal_mode(void);
