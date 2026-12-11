#include "set_spi.h"
#include "driver/spi_master.h"
#include "mcp2515.h"
#include "esp_log.h"

esp_err_t set_spi_init(int miso_gpio, int mosi_gpio, int sclk_gpio, int cs_gpio)
{
    if (MCP2515_Object == NULL) {
        ESP_LOGE("SPI", "MCP2515_Object non inizializzato");
        return ESP_ERR_INVALID_STATE;
    }

    spi_bus_config_t bus_cfg = {
        .miso_io_num = miso_gpio,
        .mosi_io_num = mosi_gpio,
        .sclk_io_num = sclk_gpio,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 0
    };

    // The MCP2515 uses SPI mode 0 (CPOL = 0, CPHA = 0).
    spi_device_interface_config_t dev_cfg = {
        .mode = 0,
        .clock_speed_hz = 1000000,
        .spics_io_num = cs_gpio,
        .queue_size = 4
    };

    // Let ESP-IDF select the SPI DMA channel.
    esp_err_t ret = spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH_AUTO);

    if (ret != ESP_OK) {
        ESP_LOGE("SPI", "errore nella inizializzazione: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = spi_bus_add_device(SPI2_HOST, &dev_cfg, &MCP2515_Object->spi);

    if (ret != ESP_OK) {
        ESP_LOGE("SPI", "errore nell aggiunta disp: %s", esp_err_to_name(ret));
        spi_bus_free(SPI2_HOST);
        return ret;
    }
    ESP_LOGI("SPI", "Bus SPI e dispositivo configurati ");
    return ESP_OK;
}
