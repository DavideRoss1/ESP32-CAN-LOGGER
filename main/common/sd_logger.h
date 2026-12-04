#ifndef SD_LOGGER_H
#define SD_LOGGER_H
#include "esp_err.h"
#include "can_message.h"

//inizializzazione di controller, bus, slot, sd + mount
esp_err_t sd_init (void); 

//scrive una riga nel file di log
esp_err_t sd_write_log(const CAN_Message *msg); 

esp_err_t clear_csv(const char *filename);

/*
leggerà il file di config 
sd_read_config()

*/
#endif