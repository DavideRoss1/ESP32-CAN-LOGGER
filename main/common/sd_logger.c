#include "sd_logger.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"
#include <stdio.h>
#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>

#define MAX_CHAR_SIZE 64

#define MOUNT_POINT "/sdcard"

static FILE *log_file = NULL;

esp_err_t sd_open_file(void)
{
    log_file = fopen(MOUNT_POINT "/logger.csv", "a");

    if (log_file == NULL) {
        ESP_LOGE("main", "errore nell'apertura del file");
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t sd_close_file(void)
{
    if (log_file == NULL) {
        return ESP_FAIL;
    }

    int ret = fclose(log_file);

    log_file = NULL;

    if (ret != 0) {
        ESP_LOGE("main", "errore chiusura del file csv");
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t sd_init(void)
{
    const char mount_point[] = MOUNT_POINT;

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    sdmmc_slot_config_t slot_config = SDMMC_SLOT_CONFIG_DEFAULT();

    slot_config.clk = GPIO_NUM_1;
    slot_config.cmd = GPIO_NUM_2;
    slot_config.d0 = GPIO_NUM_35;
    slot_config.d1 = GPIO_NUM_36;
    slot_config.d2 = GPIO_NUM_37;
    slot_config.d3 = GPIO_NUM_38;

    slot_config.width = 4;
    slot_config.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    // Preserve existing card contents if the FAT filesystem fails to mount.
    esp_vfs_fat_mount_config_t mount_config = {
        .format_if_mount_failed = false,

        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };

    sdmmc_card_t *card = NULL;

    esp_err_t ret = esp_vfs_fat_sdmmc_mount(mount_point, &host, &slot_config, &mount_config, &card);

    if (ret != ESP_OK) {
        ESP_LOGE("main", "ERRORE: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI("main", "SD montata correttamente ");

    sdmmc_card_print_info(stdout, card);

    return ESP_OK;
}

esp_err_t sd_write_log(const CAN_Message *msg)
{
    static int count = 1;

    if (msg == NULL || msg->dlc > 8) {
        ESP_LOGE("main", "Messaggio CAN non valido");
        return ESP_FAIL;
    }

    if (log_file == NULL) {
        return ESP_FAIL;
    }

    int errore = 0;

    // Write the frame number, ID, DLC, payload bytes, and source channel in order.
    if (fprintf(log_file, "FRAME %d,0x%lX, %u", (count), (unsigned long)msg->id,
                (unsigned)msg->dlc) < 0) {
        errore = 1;
    }

    for (size_t i = 0; i < msg->dlc && !errore; i++) {
        if (fprintf(log_file, ",%02X", (unsigned)msg->data[i]) < 0) {
            errore = 1;
        }
    }

    if (!errore && fprintf(log_file, ",CAN%u\n", (unsigned)msg->channel) < 0) {
        errore = 1;
    }

    if (errore == 1) {
        ESP_LOGE("main", "errore nella scrittura frame in csv");
        return ESP_FAIL;
    }

    // Advance the frame number only after all fields have been written.
    count++;
    return ESP_OK;
}

esp_err_t clear_csv(const char *filename)
{
    FILE *file = fopen(filename, "w");

    if (file == NULL) {
        printf("Errore apertura file CSV\n");
        return ESP_FAIL;
    }

    fclose(file);

    printf("File CSV svuotato correttamente\n");
    return ESP_OK;
}
