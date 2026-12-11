
#include "can_log_task.h"
#include "can_message.h"
#include "can_stats.h"
#include "esp_log.h"
#include "sd_logger.h"
#include "twai_can.h"
#include "mcp_can.h"
#include "driver/gpio.h"

#define CAPTURE_DURATION_MS 20000
#define CAN_QUEUE_CAPACITY   50
#define CAPTURE_CAN1         1
#define CAPTURE_CAN2         1
#define PRINT_CSV            0

void app_main(void)
{
    //configuro il mcp se can2 è attivo
    if (CAPTURE_CAN2) {
        esp_err_t ret = mcp_can_test_spi(GPIO_NUM_11, GPIO_NUM_10, GPIO_NUM_9, GPIO_NUM_46);
        if (ret == ESP_OK) {
            ret = mcp_can_set_bitrate();
        }
        if (ret != ESP_OK) {
            ESP_LOGE("main", "Inizializzazione CAN2: %s", esp_err_to_name(ret));
            return;
        }
    }

    //creo la queue condivisa dai due canali
    QueueHandle_t can_queue = xQueueCreate(CAN_QUEUE_CAPACITY, sizeof(CAN_Message));
    if (can_queue == NULL) {
        ESP_LOGE("TWAI", "Errore creazione coda");
        return;
    }

    twai_node_handle_t node_hndl = NULL;
    if (CAPTURE_CAN1) {
        twai_can_init(can_queue, &node_hndl);
    }

    esp_err_t ret=sd_init(); 
        if(ret!=ESP_OK){
             ESP_LOGE("main","errore inizializzazione sd "); 
            return; 
    }

    
        // Svuoto il CSV prima di iniziare una nuova acquisizione
    ret = clear_csv("/sdcard/logger.csv");

    if (ret != ESP_OK) {
        ESP_LOGE("main", "Errore svuotamento CSV");
        return;
    }

    ESP_LOGI("main", "CSV azzerato: pronto per il logging");

    //passo la queue e il riferimento al main per le notifiche
    can_log_task_params_t log_params = {
        .can_queue = can_queue,
        .main_handle = xTaskGetCurrentTaskHandle(),
    };

    mcp_can_rx_task_params_t can2_params = {
        .can_queue = can_queue,
        .main_handle = log_params.main_handle,
    };
    can_stats_reset(CAN_QUEUE_CAPACITY);

    if (CAPTURE_CAN2 && mcp_can_set_normal_mode() != ESP_OK) {
        return;
    }

    ret=sd_open_file(); 

    if(ret!=ESP_OK){
        ESP_LOGE("main", "errore apertura CSV"); 
        
        vQueueDelete(can_queue); 
        return; 
    }


    //avvio il logger prima di iniziare a leggere i frame
    if (xTaskCreate(CAN_LOG_TASK, "can_log_task", 3072, &log_params, 3, NULL) != pdPASS) {
        ESP_LOGE("main", "Errore creazione task logger");
        sd_close_file(); 
        vQueueDelete(can_queue); 
        return;
    }

    ESP_LOGI("main", "Acquisizione per %d ms, CAN1=%d CAN2=%d, coda=%d",
             CAPTURE_DURATION_MS, CAPTURE_CAN1, CAPTURE_CAN2, CAN_QUEUE_CAPACITY);
    TaskHandle_t can2_task = NULL;
    if (CAPTURE_CAN2 &&
        xTaskCreate(mcp_can_rx_task, "can2_rx", 3072, &can2_params, 2, &can2_task) != pdPASS) {
        ESP_LOGE("main", "Errore creazione task CAN2");
        can_log_finish(can_queue);
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vQueueDelete(can_queue);
        return;
    }
    if (CAPTURE_CAN1) {
        twai_can_enable(node_hndl);
    }

    //lascio ricevere i frame per il tempo impostato
    vTaskDelay(pdMS_TO_TICKS(CAPTURE_DURATION_MS));

    //fermo la ricezione sui canali attivi
    if (can2_task != NULL) {
        xTaskNotifyGive(can2_task);
    }
    if (CAPTURE_CAN1) {
        twai_can_disable(node_hndl);
    }
    //aspetto che la task can2 abbia finito
    if (can2_task != NULL) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    }

    //aspetto che il logger svuoti la queue
    can_log_finish(can_queue);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    can_stats_print();
    vQueueDelete(can_queue);




    // Verifica del numero di righe presenti nel CSV
FILE *f = fopen("/sdcard/logger.csv", "r");

if (f == NULL) {
    ESP_LOGE("main", "Errore apertura CSV in lettura");
    return;
}

char buffer[128];
uint32_t righe = 0;

while (fgets(buffer, sizeof(buffer), f) != NULL) {

    righe++;

    if (PRINT_CSV) {
        printf("%s", buffer);
    }
}

if (ferror(f)) {
    ESP_LOGE("main", "Errore lettura CSV");
} else {
    ESP_LOGI("main", "Righe presenti nel CSV: %lu",
             (unsigned long)righe);
}

fclose(f);


}
