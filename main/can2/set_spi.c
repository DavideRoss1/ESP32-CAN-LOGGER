#include "set_spi.h"
#include "driver/spi_master.h" //api esp-idf per utilizzare spi 
#include "mcp2515.h"
#include "esp_log.h"


/* funzione di configurazione e inizializzazione
del bus SPI + configurazione del MCP2515 */

esp_err_t set_spi_init(int miso_gpio, int mosi_gpio, int sclk_gpio, int cs_gpio){

    //check per controllare se oggetto è già stato inizializzato 
    if (MCP2515_Object == NULL) {
        ESP_LOGE("SPI", "MCP2515_Object non inizializzato");
        return ESP_ERR_INVALID_STATE;
    }

    //configuriamo il bus con i relativi pin 
    spi_bus_config_t bus_cfg={

        .miso_io_num= miso_gpio,
        .mosi_io_num=mosi_gpio,
        .sclk_io_num=sclk_gpio,
        .quadwp_io_num=-1, //inutilizzati 
        .quadhd_io_num=-1, //inutilizzati 
        .max_transfer_sz=0 

    };

    //struct che descrive il dispositivo MCP da collegare 
    spi_device_interface_config_t dev_cfg={
        .mode=0, 
        /*
        significa che CPOL e CPHA sono nulli
        
    CPOL= livello del clock quando non comunica 
    CPHA= quando vengono campionati i bit rispetto al clock 
        */

        .clock_speed_hz=1000000, //10MHz ovvero 10mln di cicli di clock SPI al sec (tra esp-mcp)

        .spics_io_num= cs_gpio,

        .queue_size=4 //numero max di transazioni SPI accodabili per il disp 

    }; 



    //inizializziamo il bus SPI dell esp32 utilizzando la configurazione di bus_cfg
    esp_err_t ret= spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_CH_AUTO); //controller spi2 da usare, config, e abilitato supporto DMA + scelta risorsa DMA 

    if(ret!=ESP_OK){
        ESP_LOGE("SPI", "errore nella inizializzazione: %s", esp_err_to_name(ret)); 
        return ret; 
    }

    //aggiungo la configurazione con puntatore alla struttura che rappresenta il MCP2515 (campo che contiene handle SPI )
    ret= spi_bus_add_device(SPI2_HOST, &dev_cfg, &MCP2515_Object->spi ); 
 
    if(ret!=ESP_OK){
        ESP_LOGE("SPI", "errore nell aggiunta disp: %s", esp_err_to_name(ret)); 
        spi_bus_free(SPI2_HOST); 
        return ret; 
  
    }   
    ESP_LOGI("SPI","Bus SPI e dispositivo configurati "); 
    return ESP_OK; 

}