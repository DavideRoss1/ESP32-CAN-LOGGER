#pragma once //per evitare che il preprocessore includa più volte venga incluso lo stesso header 
#include <stdint.h>

typedef struct {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[8];
    uint8_t channel;
} CAN_Message;