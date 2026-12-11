#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"

/// Reset the per-channel counters and set the capacity of the shared FIFO.
void can_stats_reset(UBaseType_t queue_capacity);

/// Record a frame read and its enqueue result for channel 1 or 2. ISR-safe.
void can_stats_record_rx(uint8_t channel, bool queued, UBaseType_t queue_used);

/// Record a frame read error for channel 1 or 2. ISR-safe.
void can_stats_record_rx_error(uint8_t channel);

/// Record the result of a CSV row write for channel 1 or 2.
void can_stats_record_sd(uint8_t channel, bool written);

/// Print a consistent snapshot of the counters and FIFO occupancy.
void can_stats_print(void);
