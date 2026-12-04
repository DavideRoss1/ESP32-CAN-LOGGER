#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"

// Canali 1 e 2. Le funzioni RX sono utilizzabili anche da ISR.
void can_stats_reset(UBaseType_t queue_capacity);
void can_stats_record_rx(uint8_t channel, bool queued, UBaseType_t queue_used);
void can_stats_record_rx_error(uint8_t channel);
void can_stats_record_sd(uint8_t channel, bool written);
void can_stats_print(void);
