#include <stdint.h>
#include <string.h>
#include "mcp_can.h"
#include "can_message.h"
#include "can_stats.h"
#include "set_spi.h"
#include "mcp2515.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* inizializzazione della comunicazione SPI tra esp e mcp */
esp_err_t mcp_can_test_spi( 
    int miso_gpio,
    int mosi_gpio,
    int sclk_gpio,
    int cs_gpio
)
{
    //inizializzazione dell'oggetto software della lib
    ERROR_t err=MCP2515_init(); 
    if(err!=ERROR_OK){
        ESP_LOGE("mcp","errore inizializzazione oggetto MCP2515"); 
        return ESP_FAIL; 
    }

    //inizializzazione del bus SPI e del disp 
    esp_err_t ret=set_spi_init(miso_gpio,mosi_gpio,sclk_gpio,cs_gpio); 

    if (ret!=ESP_OK){
        ESP_LOGE("mcp","errore inizializzazione SPI: %s", esp_err_to_name(ret)); 
        return ESP_FAIL; 
    }


    //struttura che descrive transaz. SPI tra esp e mcp
    spi_transaction_t trans={0}; 

    trans.length=24; //24 bit
    trans.flags=SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;


    //TX_data sono i byte da inviare al MCP
    trans.tx_data[0]=0x03; //comando read 
    trans.tx_data[1] = 0x0E; // Registro CANSTAT
    trans.tx_data[2] = 0x00;//byte per generare il clock di lettura 

    esp_err_t risultato =
        spi_device_transmit(MCP2515_Object->spi, &trans);

    if (risultato != ESP_OK) {
        ESP_LOGE("CAN2", "Errore transazione SPI: %s",
                esp_err_to_name(risultato));
        return risultato;
    }




    ESP_LOGI("CAN2", "SPI: %s", esp_err_to_name(risultato));
    ESP_LOGI("CAN2", "Risposta: %02X %02X %02X",

    //RX_data sono i byte ricevuti dal MCP
         trans.rx_data[0],
         trans.rx_data[1],
         trans.rx_data[2]);

    //RESET DEL CONTROLLER MCP2515
    err=MCP2515_reset(); 

    if(err!=ERROR_OK){

        uint8_t canstat = MCP2515_readRegister(MCP_CANSTAT);
        uint8_t canctrl = MCP2515_readRegister(MCP_CANCTRL);

        ESP_LOGE("mcp", "Reset fallito, errore: %d", (int)err);
        ESP_LOGE("mcp", "CANSTAT = 0x%02X", canstat);
        ESP_LOGE("mcp", "CANCTRL = 0x%02X", canctrl);

        return ESP_FAIL;  
    }


    /* LETTURA DEL REGISTRO CANSTAT
     chiedo al mcp, attraverso spi, di restituirmi il contenuto del
    suo registro canstat */
    uint8_t canstat = MCP2515_readRegister(MCP_CANSTAT);
    ESP_LOGI("mcp", "CANSTAT = 0x%02X", canstat);

    //leggo i bit della OPMODE di can stat per verificare se in config mode 
    if ((canstat & 0xE0U) != 0x80U) {
    ESP_LOGE("CAN2", "MCP2515 non in Configuration Mode");
    return ESP_ERR_INVALID_RESPONSE;
    }
    ESP_LOGI("mcp", "MCP2515 in Configuration Mode");

    return ESP_OK; 
}


//settaggio del bitrate a 250kb/s
esp_err_t mcp_can_set_bitrate(void)
{


    ERROR_t err=MCP2515_setBitrate(CAN_250KBPS,MCP_8MHZ); 

    if (err!=ERROR_OK){
                ESP_LOGE("CAN2", "Errore configurazione bitrate");
                return ESP_FAIL; 
        }



    // Leggo i registri per verificare la configurazione
    uint8_t cnf1 = MCP2515_readRegister(MCP_CNF1);
    uint8_t cnf2 = MCP2515_readRegister(MCP_CNF2);
    uint8_t cnf3 = MCP2515_readRegister(MCP_CNF3);

    ESP_LOGI("CAN2", "CNF1 = 0x%02X", cnf1);
    ESP_LOGI("CAN2", "CNF2 = 0x%02X", cnf2);
     ESP_LOGI("CAN2", "CNF3 = 0x%02X", cnf3);

    if (cnf1 != 0x00U || cnf2 != 0xB1U || cnf3 != 0x85U) {
            ESP_LOGE("CAN2", "Registri bitrate non corretti");
            return ESP_ERR_INVALID_RESPONSE;
        }

    ESP_LOGI("CAN2", "Bitrate CAN configurato a 250 kbit/s");

    return ESP_OK;


}
//invia un comando spi al mcp x leggere un registro o uno stato, restituisce il byte ricevuto 
static esp_err_t mcp_can_spi_read(uint8_t instruction, REGISTER_t reg, uint8_t *value)
{
    unsigned response_byte;//posiz di rx_data 

    if (instruction == INSTRUCTION_READ_STATUS) {
        response_byte = 1;
    } else {
        response_byte = 2;
    }
    spi_transaction_t trans = {
        .length = (response_byte + 1) * 8,//16 o 24 bit in base a resp_byte
        .flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA,
        .tx_data = {instruction, (uint8_t)reg, 0},
    };

    esp_err_t ret = spi_device_transmit(MCP2515_Object->spi, &trans);
    if (ret == ESP_OK) {
        *value = trans.rx_data[response_byte];
    }
    return ret;
}

//controlla se il mcp ha ricevuto un messaggio CAN e se presente lo legge 
static esp_err_t mcp_can_poll_frame(CAN_FRAME frame, bool diagnostic)
{
    uint8_t status;
    esp_err_t ret = mcp_can_spi_read(INSTRUCTION_READ_STATUS, 0, &status);
    if (ret != ESP_OK) {
        if (diagnostic) {
            ESP_LOGE("CAN2", "READ STATUS (0xA0): errore SPI %s", esp_err_to_name(ret));
        }
        return ret;
    }
    if (!(status & STAT_RXIF_MASK)) {
        return ESP_ERR_NOT_FOUND;
    }

    //leggo prima RXB0 se entrambi i buffer sono pieni
    RXBn_t buffer;
    if (status & STAT_RX0IF) {
        buffer = RXB0;
    } else {
        buffer = RXB1;
    }
    ERROR_t err = MCP2515_readMessage(buffer, frame);
    if (err != ERROR_OK) {
        if (diagnostic) {
            ESP_LOGE("CAN2", "Errore lettura frame da RXB%u: %d", (unsigned)buffer, (int)err);
        }
        return ESP_FAIL;
    }
    return ESP_OK;
}

//task freeRTOS che controlla ripetutamente il mcp e inserisce i messaggi ricevuti nella coda 
void mcp_can_rx_task(void *pvParameters)
{
    const mcp_can_rx_task_params_t params = *(const mcp_can_rx_task_params_t *)pvParameters;

    //continuo a ricevere finché non arriva la notifica di stop
    while (ulTaskNotifyTake(pdTRUE, 0) == 0) {
        CAN_FRAME_t frame = {0};
        esp_err_t ret = mcp_can_poll_frame(frame, false);
        if (ret != ESP_OK) {
            if (ret != ESP_ERR_NOT_FOUND) {
                can_stats_record_rx_error(2);
            }
            //aspetto di più in caso di errore
            unsigned wait_ms;
            if (ret == ESP_ERR_NOT_FOUND) {
                wait_ms = 1;
            } else {
                wait_ms = 100;
            }
            if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait_ms)) != 0) { //con aggiornamento di freq di tick-> tick dura 1 ms  
                break;
            }
            continue;
        }

        uint32_t id;
        if (frame->can_id & CAN_EFF_FLAG) {
            id = frame->can_id & CAN_EFF_MASK;
        } else {
            id = frame->can_id & CAN_SFF_MASK;
        }
        CAN_Message msg = {
            .id = id,
            .dlc = frame->can_dlc,
            .channel = 2, //provenienza dal CAN2 
        };
        if (!(frame->can_id & CAN_RTR_FLAG)) {
            memcpy(msg.data, frame->data, msg.dlc);
        }
        //provo a inserire il frame in coda senza aspettare
        const bool queued = xQueueSend(params.can_queue, &msg, 0) == pdPASS;
        UBaseType_t queue_used;
        if (queued) {
            queue_used = uxQueueMessagesWaiting(params.can_queue);
        } else {
            queue_used = 0;
        }
        can_stats_record_rx(2, queued, queue_used);
    }

    xTaskNotifyGive(params.main_handle);
    vTaskDelete(NULL);
}

esp_err_t mcp_can_set_normal_mode(void){

    ERROR_t err=MCP2515_setNormalMode(); 
    if(err!=ERROR_OK){
        ESP_LOGE("CAN2","Errore nel passaggio alla normal mode"); 
        return ESP_FAIL; 
    }

    uint8_t canstat;
    esp_err_t ret = mcp_can_spi_read(INSTRUCTION_READ, MCP_CANSTAT, &canstat);
    if (ret != ESP_OK) {
        ESP_LOGE("CAN2", "Verifica Normal Mode, errore SPI: %s", esp_err_to_name(ret));
        return ret;
    }
    if ((canstat & CANSTAT_OPMOD) != CANCTRL_REQOP_NORMAL) {
        ESP_LOGE("CAN2", "Normal Mode non confermata, CANSTAT = 0x%02X", (unsigned)canstat);
        return ESP_ERR_INVALID_RESPONSE;
    }
    ESP_LOGI("CAN2", "MCP2515 in Normal Mode");

    return ESP_OK; 

}
