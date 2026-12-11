#pragma once

#include <stdint.h>

/// Common FIFO entry for classic CAN frames from either receiver.
typedef struct {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[8];
    uint8_t channel;
} CAN_Message;
