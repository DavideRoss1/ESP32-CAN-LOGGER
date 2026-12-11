#pragma once

#include "esp_err.h"

/// Configure SPI2 and attach the MCP2515 to the bus.
esp_err_t set_spi_init(int miso_gpio, int mosi_gpio, int sclk_gpio, int cs_gpio);
