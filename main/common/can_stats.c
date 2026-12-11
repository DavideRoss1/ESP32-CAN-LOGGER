#include "can_stats.h"

#include <inttypes.h>
#include <stdio.h>

typedef struct {
    uint32_t rx_count;
    uint32_t queued_count;
    uint32_t dropped_queue;
    uint32_t logged_count;
    uint32_t sd_errors;
    uint32_t rx_errors;
} can_channel_stats_t;

// The TWAI ISR and the FreeRTOS tasks share these counters.
static portMUX_TYPE stats_lock = portMUX_INITIALIZER_UNLOCKED;

static struct {
    can_channel_stats_t channels[2];
    UBaseType_t queue_capacity;
    UBaseType_t queue_peak;
} stats;

void can_stats_reset(UBaseType_t queue_capacity)
{
    portENTER_CRITICAL(&stats_lock);
    stats = (typeof(stats)){.queue_capacity = queue_capacity};
    portEXIT_CRITICAL(&stats_lock);
}

void can_stats_record_rx(uint8_t channel, bool queued, UBaseType_t queue_used)
{
    portENTER_CRITICAL_SAFE(&stats_lock);
    can_channel_stats_t *entry = &stats.channels[channel - 1];
    ++entry->rx_count;
    if (queued) {
        ++entry->queued_count;
    } else {
        ++entry->dropped_queue;
        // A failed nonblocking send indicates that the FIFO was full.
        queue_used = stats.queue_capacity;
    }
    if (queue_used > stats.queue_peak) {
        stats.queue_peak = queue_used;
    }
    portEXIT_CRITICAL_SAFE(&stats_lock);
}

void can_stats_record_rx_error(uint8_t channel)
{
    portENTER_CRITICAL_SAFE(&stats_lock);
    ++stats.channels[channel - 1].rx_errors;
    portEXIT_CRITICAL_SAFE(&stats_lock);
}

void can_stats_record_sd(uint8_t channel, bool written)
{
    portENTER_CRITICAL(&stats_lock);
    can_channel_stats_t *entry = &stats.channels[channel - 1];
    if (written) {
        ++entry->logged_count;
    } else {
        ++entry->sd_errors;
    }
    portEXIT_CRITICAL(&stats_lock);
}

void can_stats_print(void)
{
    // Copy under the lock and print after releasing it.
    portENTER_CRITICAL(&stats_lock);
    const typeof(stats) snapshot = stats;
    portEXIT_CRITICAL(&stats_lock);

    printf("\n========== STATISTICHE LOGGER ==========\n");
    for (unsigned i = 0; i < 2; ++i) {
        const can_channel_stats_t *entry = &snapshot.channels[i];

        printf("\nCAN %u\n"
               "Frame ricevuti:          %" PRIu32 "\n"
               "Frame inseriti in queue: %" PRIu32 "\n"
               "Frame scartati queue:    %" PRIu32 "\n",
               i + 1, entry->rx_count, entry->queued_count, entry->dropped_queue);

        printf("Frame salvati su SD: %" PRIu32 "\n", entry->logged_count);

        printf("Errori scrittura su SD: %" PRIu32 "\n", entry->sd_errors);

        printf("Errori ricezione : %" PRIu32 "\n", entry->rx_errors);
    }

    printf("\n ---CODA CONDIVISA--- \n");

    printf("Capacita queue: %u \n", (unsigned)snapshot.queue_capacity);

    printf("Occupazione max osservata: %u \n", (unsigned)snapshot.queue_peak);

    printf("\n========================================\n");
}
