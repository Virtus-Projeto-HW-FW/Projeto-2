#include "test_commands.h"

#include <math.h>
#include <string.h>

static protocol_error_t execute(void *context, const protocol_frame_t *request,
                                protocol_frame_t *response)
{
    test_commands_state_t *state = context;
    float values[3];
    uint8_t loop = 0U;
    size_t i;
    size_t offset = 0U;

    switch (request->command) {
    case CMD_PING:
    case CMD_GET_INFO:
        response->command = (request->command == CMD_PING) ? RSP_ACK : RSP_DATA;
        response->length = (uint8_t)(sizeof(TEST_FIRMWARE_VERSION) - 1U);
        (void)memcpy(response->payload, TEST_FIRMWARE_VERSION, response->length);
        return PROTOCOL_ERROR_NONE;
    case CMD_GET_SENSORS:
        response->command = RSP_DATA;
        response->length = 12U;
        for (i = 0U; i < 3U; ++i) {
            state->sensor_state ^= state->sensor_state << 13U;
            state->sensor_state ^= state->sensor_state >> 17U;
            state->sensor_state ^= state->sensor_state << 5U;
            values[i] = (float)(state->sensor_state % 10000U) / 100.0F;
            (void)protocol_encode_float(values[i], &response->payload[i * 4U]);
        }
        return PROTOCOL_ERROR_NONE;
    case CMD_SET_PID:
    case CMD_GET_PID:
    case CMD_SET_SETPOINT:
    case CMD_GET_SETPOINT:
        loop = request->payload[0];
        if (loop >= 2U) {
            return PROTOCOL_ERROR_INVALID_LOOP;
        }
        offset = 1U;
        break;
    default:
        break;
    }

    switch (request->command) {
    case CMD_SET_GAINS:
    case CMD_SET_PID:
        for (i = 0U; i < 3U; ++i) {
            (void)protocol_decode_float(&request->payload[offset + i * 4U], &values[i]);
            if (!isfinite(values[i]) || values[i] < 0.0F || values[i] > 1000.0F) {
                return PROTOCOL_ERROR_INVALID_VALUE;
            }
        }
        (void)memcpy(state->gains[loop], values, sizeof(values));
        response->command = RSP_ACK;
        return PROTOCOL_ERROR_NONE;
    case CMD_GET_GAINS:
    case CMD_GET_PID:
        response->command = RSP_DATA;
        response->length = 12U;
        for (i = 0U; i < 3U; ++i) {
            (void)protocol_encode_float(state->gains[loop][i], &response->payload[i * 4U]);
        }
        return PROTOCOL_ERROR_NONE;
    case CMD_SET_SETPOINT:
        (void)protocol_decode_float(&request->payload[1], &values[0]);
        if (!isfinite(values[0])) {
            return PROTOCOL_ERROR_INVALID_VALUE;
        }
        state->setpoints[loop] = values[0];
        response->command = RSP_ACK;
        return PROTOCOL_ERROR_NONE;
    case CMD_GET_SETPOINT:
        response->command = RSP_DATA;
        response->length = 4U;
        (void)protocol_encode_float(state->setpoints[loop], response->payload);
        return PROTOCOL_ERROR_NONE;
    default:
        return PROTOCOL_ERROR_UNKNOWN_CMD;
    }
}

command_handler_t test_commands_init(test_commands_state_t *state)
{
    /* One application instance; registration is static and needs no heap. */
    static command_handler_entry_t entries[] = {
        {CMD_SET_GAINS, 12U, execute, NULL},
        {CMD_GET_GAINS, 0U, execute, NULL},
        {CMD_GET_SENSORS, 0U, execute, NULL},
        {CMD_PING, 0U, execute, NULL},
        {CMD_GET_INFO, 0U, execute, NULL},
        {CMD_SET_PID, 13U, execute, NULL},
        {CMD_GET_PID, 1U, execute, NULL},
        {CMD_SET_SETPOINT, 5U, execute, NULL},
        {CMD_GET_SETPOINT, 1U, execute, NULL}
    };
    command_handler_t handler = {entries, sizeof(entries) / sizeof(entries[0])};
    size_t i;
    if (state == NULL) {
        handler.entries = NULL;
        handler.count = 0U;
        return handler;
    }
    (void)memset(state, 0, sizeof(*state));
    state->sensor_state = 1U;
    for (i = 0U; i < handler.count; ++i) {
        entries[i].context = state;
    }
    return handler;
}
