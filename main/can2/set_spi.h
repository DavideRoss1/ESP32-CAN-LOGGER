#pragma once //evitiamo che il contenuto dell'header venga incluso piu volte 

#include "esp_err.h"

//funzione di inizializzazione comunicazione SPI con MCP2515

esp_err_t set_spi_init(

    int miso_gpio,
    int mosi_gpio,
    int sclk_gpio,
    int cs_gpio

); 