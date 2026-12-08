#ifndef TEST_COMMANDS_H
#define TEST_COMMANDS_H

#include "command_handler.h"

#define TEST_FIRMWARE_VERSION "1.0.0"

typedef struct {
    float gains[2][3];
    float setpoints[2];
    uint32_t sensor_state;
} test_commands_state_t;

/* State and returned registration table must remain alive while in use. */
command_handler_t test_commands_init(test_commands_state_t *state);

#endif
