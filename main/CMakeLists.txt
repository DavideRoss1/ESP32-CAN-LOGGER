idf_component_register(SRCS "can2/set_spi.c" "common/sd_logger.c" "main.c" "can1/twai_can.c" "common/can_log_task.c" "can2/mcp_can.c" "common/can_stats.c"
                    INCLUDE_DIRS "." "can1" "can2" "common"
                   PRIV_REQUIRES 
                   esp_driver_twai 
                   esp_driver_gpio
                   esp_driver_spi
                   sdmmc
                   esp_driver_sdmmc
                   fatfs 
                   esp_timer
                   mcp2515
                   )
