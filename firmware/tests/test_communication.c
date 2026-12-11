#include "protocol.h"
#include "command_handler.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static protocol_error_t custom_handler(void *context, const protocol_frame_t *request,
                                       protocol_frame_t *response)
{
    (void)request;
    response->command = RSP_DATA;
    response->length = 1U;
    response->payload[0] = *(const uint8_t *)context;
    return PROTOCOL_ERROR_NONE;
}

static protocol_frame_t exchange(command_handler_t *handler, uint8_t cmd, uint8_t seq,
                                 const uint8_t *payload, uint8_t length)
{
    protocol_frame_t request = {0}, decoded, response;
    uint8_t bytes[PROTOCOL_FRAME_SIZE];
    request.command = cmd;
    request.sequence = seq;
    request.length = length;
    if (length != 0U) memcpy(request.payload, payload, length);
    assert(protocol_encode(&request, bytes, sizeof(bytes)) == STATUS_OK);
    assert(protocol_decode(bytes, sizeof(bytes), &decoded) == STATUS_OK);
    assert(command_handler_process(handler, &decoded, &response) == STATUS_OK);
    assert(response.sequence == seq);
    assert(protocol_encode(&response, bytes, sizeof(bytes)) == STATUS_OK);
    assert(protocol_decode(bytes, sizeof(bytes), &decoded) == STATUS_OK);
    return decoded;
}

static void vectors(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256], name[64], expected[32], dispatch_expected[32], hex[100];
    unsigned int byte;
    size_t i;
    unsigned int count = 0U;
    uint8_t bytes[PROTOCOL_FRAME_SIZE], encoded[PROTOCOL_FRAME_SIZE];
    protocol_frame_t frame, response;
    command_handler_state_t state;
    command_handler_t handler;
    assert(command_handler_init(&handler, &state) == STATUS_OK);
    assert(f != NULL && fgets(line, sizeof(line), f) != NULL);
    while (fgets(line, sizeof(line), f) != NULL) {
        status_t status;
        assert(sscanf(line, "%63[^,],%31[^,],%31[^,],%99s", name, expected,
                      dispatch_expected, hex) == 4);
        assert(strlen(hex) == PROTOCOL_FRAME_SIZE * 2U);
        for (i = 0U; i < sizeof(bytes); ++i) {
            assert(sscanf(&hex[i * 2U], "%2x", &byte) == 1);
            bytes[i] = (uint8_t)byte;
        }
        status = protocol_decode(bytes, sizeof(bytes), &frame);
        if (strcmp(expected, "ok") == 0) {
            assert(status == STATUS_OK);
            assert(protocol_encode(&frame, encoded, sizeof(encoded)) == STATUS_OK);
            assert(memcmp(bytes, encoded, sizeof(bytes)) == 0);
            if (strcmp(dispatch_expected, "not_applicable") != 0) {
                assert(command_handler_process(&handler, &frame, &response) == STATUS_OK);
                if (strcmp(dispatch_expected, "ack") == 0) {
                    assert(response.command == RSP_ACK);
                } else if (strcmp(dispatch_expected, "data") == 0) {
                    assert(response.command == RSP_DATA);
                } else {
                    assert(strcmp(dispatch_expected, "nak_unknown") == 0 &&
                           response.command == RSP_NAK &&
                           response.payload[0] == PROTOCOL_ERROR_UNKNOWN_CMD);
                }
            }
        } else if (strcmp(expected, "bad_crc") == 0) {
            assert(status == STATUS_BAD_CRC);
        } else {
            assert(strcmp(expected, "bad_length") == 0 && status == STATUS_BAD_LENGTH);
        }
        ++count;
    }
    assert(count == 13U);
    fclose(f);
}

/** @brief Same as vectors(), but for the unpadded, variable-length UART
 *         vectors (protocol_decode_frame/protocol_encode_frame). */
static status_t fixed_sensors(void *context, protocol_sensors_t *sensors)
{
    (void)context;
    sensors->current = 1.0F;
    sensors->temperature = 2.0F;
    sensors->photodetector1 = 3.0F;
    sensors->photodetector2 = 4.0F;
    return STATUS_OK;
}

static void vectors_uart(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[256], name[64], expected[32], dispatch_expected[32], hex[100];
    unsigned int byte;
    size_t i;
    size_t hex_length;
    size_t byte_length;
    size_t encoded_length;
    float response_value;
    unsigned int count = 0U;
    uint8_t bytes[PROTOCOL_FRAME_MAX_SIZE], encoded[PROTOCOL_FRAME_MAX_SIZE];
    protocol_frame_t frame, response;
    command_handler_state_t state;
    command_handler_t handler;
    assert(command_handler_init(&handler, &state) == STATUS_OK);
    assert(command_handler_set_sensor_source(&state, fixed_sensors, NULL) == STATUS_OK);
    assert(f != NULL && fgets(line, sizeof(line), f) != NULL);
    while (fgets(line, sizeof(line), f) != NULL) {
        status_t status;
        assert(sscanf(line, "%63[^,],%31[^,],%31[^,],%99s", name, expected,
                      dispatch_expected, hex) == 4);
        hex_length = strlen(hex);
        assert((hex_length % 2U) == 0U);
        byte_length = hex_length / 2U;
        assert(byte_length <= sizeof(bytes));
        for (i = 0U; i < byte_length; ++i) {
            assert(sscanf(&hex[i * 2U], "%2x", &byte) == 1);
            bytes[i] = (uint8_t)byte;
        }
        status = protocol_decode_frame(bytes, byte_length, &frame);
        if (strcmp(expected, "ok") == 0) {
            assert(status == STATUS_OK);
            assert(protocol_encode_frame(&frame, encoded, sizeof(encoded), &encoded_length) ==
                  STATUS_OK);
            assert((encoded_length == byte_length) && (memcmp(bytes, encoded, byte_length) == 0));
            if (strcmp(dispatch_expected, "not_applicable") != 0) {
                assert(command_handler_process(&handler, &frame, &response) == STATUS_OK);
                if (strcmp(dispatch_expected, "ack") == 0) {
                    assert(response.command == RSP_ACK);
                } else if (strcmp(dispatch_expected, "data") == 0) {
                    assert(response.command == RSP_DATA);
                    if (strcmp(name, "get_sensors") == 0) {
                        /* Must reproduce the get_sensors_data vector's payload. */
                        assert(response.length == PROTOCOL_SENSORS_SIZE && response.sequence == 7U);
                        assert(protocol_decode_float(&response.payload[12], &response_value) == STATUS_OK &&
                               response_value == 4.0F);
                    }
                } else {
                    assert(strcmp(dispatch_expected, "nak_unknown") == 0 &&
                           response.command == RSP_NAK &&
                           response.payload[0] == PROTOCOL_ERROR_UNKNOWN_CMD);
                }
            }
        } else if (strcmp(expected, "bad_crc") == 0) {
            assert(status == STATUS_BAD_CRC);
        } else {
            assert(strcmp(expected, "bad_length") == 0 && status == STATUS_BAD_LENGTH);
        }
        ++count;
    }
    assert(count == 15U);
    fclose(f);
}

int main(int argc, char **argv)
{
    command_handler_state_t state;
    command_handler_t handler;
    protocol_frame_t rsp, frame = {0};
    uint8_t payload[13] = {0}, bytes[PROTOCOL_FRAME_SIZE];
    float value;
    uint8_t loop;
    size_t i;
    uint16_t crc;
    uint8_t custom_value = 0x5aU;
    command_handler_entry_t custom_entry = {0x40U, 0U, custom_handler, &custom_value};
    command_handler_t custom = {&custom_entry, 1U};
    assert(argc == 3);
    assert(command_handler_init(&handler, &state) == STATUS_OK);
    vectors(argv[1]);
    vectors_uart(argv[2]);
    assert(protocol_crc16((const uint8_t *)"123456789", 9U, &crc) == STATUS_OK && crc == 0x29b1U);
    frame.length = 32U;
    memset(frame.payload, 0x5a, sizeof(frame.payload));
    assert(protocol_encode(&frame, bytes, sizeof(bytes)) == STATUS_OK);
    assert(protocol_decode(bytes, sizeof(bytes), &rsp) == STATUS_OK && rsp.length == 32U);
    frame.length = 33U;
    assert(protocol_encode(&frame, bytes, sizeof(bytes)) == STATUS_BAD_LENGTH);
    rsp = exchange(&handler, 0xeeU, 200U, NULL, 0U);
    assert(rsp.command == RSP_NAK && rsp.payload[0] == PROTOCOL_ERROR_UNKNOWN_CMD);
    rsp = exchange(&custom, 0x40U, 199U, NULL, 0U);
    assert(rsp.command == RSP_DATA && rsp.length == 1U && rsp.payload[0] == 0x5aU);
    rsp = exchange(&handler, CMD_SET_PID, 201U, payload, 1U);
    assert(rsp.command == RSP_NAK && rsp.payload[0] == PROTOCOL_ERROR_BAD_LENGTH);
    payload[0] = 2U;
    rsp = exchange(&handler, CMD_GET_PID, 202U, payload, 1U);
    assert(rsp.command == RSP_NAK && rsp.payload[0] == PROTOCOL_ERROR_INVALID_LOOP);
    payload[0] = 0U;
    rsp = exchange(&handler, CMD_GET_PID, 203U, payload, 1U);
    for (i = 0U; i < 3U; ++i) {
        assert(protocol_decode_float(&rsp.payload[i * 4U], &value) == STATUS_OK && value == 0.0F);
    }
    for (loop = 0U; loop < 2U; ++loop) {
        payload[0] = loop;
        for (i = 0U; i < 3U; ++i) {
            assert(protocol_encode_float((float)(loop * 10U + (uint8_t)i + 1U), &payload[1U + i * 4U]) == STATUS_OK);
        }
        rsp = exchange(&handler, CMD_SET_PID, loop, payload, 13U);
        assert(rsp.command == RSP_ACK);
        assert(protocol_encode_float((float)loop - 2.5F, &payload[1]) == STATUS_OK);
        rsp = exchange(&handler, CMD_SET_SETPOINT, loop, payload, 5U);
        assert(rsp.command == RSP_ACK);
    }
    for (loop = 0U; loop < 2U; ++loop) {
        payload[0] = loop;
        rsp = exchange(&handler, CMD_GET_PID, (uint8_t)(10U + loop), payload, 1U);
        assert(rsp.command == RSP_DATA && rsp.length == 12U);
        for (i = 0U; i < 3U; ++i) {
            assert(protocol_decode_float(&rsp.payload[i * 4U], &value) == STATUS_OK);
            assert(value == (float)(loop * 10U + (uint8_t)i + 1U));
        }
        rsp = exchange(&handler, CMD_GET_SETPOINT, loop, payload, 1U);
        assert(rsp.command == RSP_DATA && rsp.length == 4U);
        assert(protocol_decode_float(rsp.payload, &value) == STATUS_OK && value == (float)loop - 2.5F);
    }
    payload[0] = 0U;
    assert(protocol_encode_float(INFINITY, &payload[1]) == STATUS_OK);
    rsp = exchange(&handler, CMD_SET_SETPOINT, 90U, payload, 5U);
    assert(rsp.command == RSP_NAK && rsp.payload[0] == PROTOCOL_ERROR_INVALID_VALUE);
    assert(protocol_encode_float(NAN, &payload[1]) == STATUS_OK);
    rsp = exchange(&handler, CMD_SET_PID, 91U, payload, 13U);
    assert(rsp.command == RSP_NAK && rsp.payload[0] == PROTOCOL_ERROR_INVALID_VALUE);
    rsp = exchange(&handler, CMD_GET_PID, 92U, payload, 1U);
    assert(protocol_decode_float(rsp.payload, &value) == STATUS_OK && value == 1.0F);
    assert(protocol_encode_float(1001.0F, &payload[1]) == STATUS_OK);
    rsp = exchange(&handler, CMD_SET_PID, 94U, payload, 13U);
    assert(rsp.command == RSP_NAK && rsp.payload[0] == PROTOCOL_ERROR_INVALID_VALUE);
    rsp = exchange(&handler, CMD_PING, 255U, NULL, 0U);
    assert(rsp.command == RSP_ACK && rsp.length == 5U);
    puts("communication tests passed");
    return 0;
}
