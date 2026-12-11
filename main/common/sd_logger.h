#ifndef SD_LOGGER_H
#define SD_LOGGER_H

#include "esp_err.h"
#include "can_message.h"

/// Initialize the four-bit SDMMC interface and mount the FAT filesystem.
esp_err_t sd_init(void);

/// Append one CAN frame as a CSV row to the open log stream.
esp_err_t sd_write_log(const CAN_Message *msg);

/// Truncate the CSV before starting a new capture.
esp_err_t clear_csv(const char *filename);

/// Open the capture CSV in append mode.
esp_err_t sd_open_file(void);

/// Close the CSV stream and report any close error.
esp_err_t sd_close_file(void);

#endif
