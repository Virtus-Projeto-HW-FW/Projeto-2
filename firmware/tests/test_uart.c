#include "uart_transport.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t tick;
static uint8_t *armed_rx_buf;
static uint16_t armed_rx_size;
static int rx_arm_count;
static int rx_fail;
static int abort_fail;
static int abort_tx_count;
static uint8_t tx_seen[PROTOCOL_FRAME_MAX_SIZE];
static uint16_t tx_len_seen;
static int tx_count;
static int tx_fail;

HAL_StatusTypeDef HAL_UARTEx_ReceiveToIdle_DMA(UART_HandleTypeDef *huart, uint8_t *data, uint16_t size)
{
    (void)huart;
    ++rx_arm_count;
    if (rx_fail) {
        return HAL_ERROR;
    }
    armed_rx_buf = data;
    armed_rx_size = size;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *huart)
{
    (void)huart;
    return abort_fail ? HAL_ERROR : HAL_OK;
}
HAL_StatusTypeDef HAL_UART_AbortTransmit(UART_HandleTypeDef *huart)
{
    (void)huart;
    ++abort_tx_count;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *huart, const uint8_t *data, uint16_t size)
{
    (void)huart;
    ++tx_count;
    if (tx_fail) {
        return HAL_ERROR;
    }
    memcpy(tx_seen, data, size);
    tx_len_seen = size;
    return HAL_OK;
}
uint32_t HAL_GetTick(void) { return tick; }

static size_t build(uint8_t command, uint8_t sequence, const uint8_t *payload,
                    uint8_t length, uint8_t *out)
{
    protocol_frame_t frame;
    size_t out_length = 0U;
    memset(&frame, 0, sizeof(frame));
    frame.command = command;
    frame.sequence = sequence;
    frame.length = length;
    if (length != 0U) {
        memcpy(frame.payload, payload, length);
    }
    assert(protocol_encode_frame(&frame, out, PROTOCOL_FRAME_MAX_SIZE, &out_length) == STATUS_OK);
    return out_length;
}

/** @brief Simulate the DMA having written @p length new bytes, starting at
 *         the position it last reported (models continued circular writes
 *         regardless of whether the application already consumed earlier
 *         bytes). */
static void push_bytes(uart_transport_t *self, UART_HandleTypeDef *huart,
                       const uint8_t *data, size_t length)
{
    size_t pos = self->rx_event_pos;
    size_t i;
    for (i = 0U; i < length; ++i) {
        self->dma_buffer[(pos + i) % UART_TRANSPORT_RX_BUFFER_SIZE] = data[i];
    }
    uart_transport_on_rx_event(self, huart, (uint16_t)((pos + length) % UART_TRANSPORT_RX_BUFFER_SIZE));
}

int main(void)
{
    DMA_HandleTypeDef rxdma = {0};
    UART_HandleTypeDef huart = {&rxdma};
    UART_HandleTypeDef other = {&rxdma};
    uart_transport_config_t config = {&huart, 50U};
    uart_transport_t t;
    transport_t transport;
    transport_event_t event;
    const uint8_t *data;
    size_t length;
    uint8_t frame[PROTOCOL_FRAME_MAX_SIZE];
    size_t frame_length;

    assert(uart_transport_init(&t, &config) == STATUS_OK);
    transport = uart_transport_interface(&t);
    assert((rx_arm_count == 1) && (armed_rx_buf == t.dma_buffer) &&
           (armed_rx_size == UART_TRANSPORT_RX_BUFFER_SIZE));

    /* A callback for a different handle must be ignored. */
    uart_transport_on_rx_event(&t, &other, 10U);
    assert((transport.poll(transport.context, &event) == STATUS_OK) &&
          (event == TRANSPORT_EVENT_NONE));

    /* 1. Complete frame delivered by a single DMA event. */
    frame_length = build(CMD_PING, 7U, NULL, 0U, frame);
    push_bytes(&t, &huart, frame, frame_length);
    assert((transport.poll(transport.context, &event) == STATUS_OK) &&
          (event == TRANSPORT_EVENT_FRAME_RECEIVED));
    assert(transport.receive(transport.context, &data, &length) == STATUS_OK);
    {
        protocol_frame_t decoded;
        assert(protocol_decode_frame(data, length, &decoded) == STATUS_OK);
        assert((decoded.command == CMD_PING) && (decoded.sequence == 7U));
    }

    /* 2. Fragmented arrival: header first, payload+CRC in a later event. */
    {
        uint8_t payload[5] = {1U, 2U, 3U, 4U, 5U};
        frame_length = build(CMD_SET_SETPOINT, 8U, payload, 5U, frame);
        push_bytes(&t, &huart, frame, 4U);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_NONE));
        push_bytes(&t, &huart, &frame[4], frame_length - 4U);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_FRAME_RECEIVED));
        assert(transport.receive(transport.context, &data, &length) == STATUS_OK);
        {
            protocol_frame_t decoded;
            assert(protocol_decode_frame(data, length, &decoded) == STATUS_OK);
            assert((decoded.command == CMD_SET_SETPOINT) && (decoded.sequence == 8U));
        }
    }

    /* 3. A frame spanning the circular buffer's wraparound point. */
    {
        uint8_t noise[UART_TRANSPORT_RX_BUFFER_SIZE];
        size_t near_end = UART_TRANSPORT_RX_BUFFER_SIZE - 5U;
        memset(noise, 0x00, near_end);
        push_bytes(&t, &huart, noise, near_end); /* advance the write pointer near the end */
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_NONE));
        frame_length = build(CMD_GET_INFO, 9U, NULL, 0U, frame);
        assert(frame_length > 5U); /* must actually straddle the wraparound */
        push_bytes(&t, &huart, frame, frame_length);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_FRAME_RECEIVED));
        assert(transport.receive(transport.context, &data, &length) == STATUS_OK);
        {
            protocol_frame_t decoded;
            assert(protocol_decode_frame(data, length, &decoded) == STATUS_OK);
            assert((decoded.command == CMD_GET_INFO) && (decoded.sequence == 9U));
        }
    }

    /* 4. An incomplete frame abandoned by the inter-byte timeout must not
     *    corrupt the next valid frame. */
    {
        uint8_t payload[13] = {0U};
        frame_length = build(CMD_SET_PID, 11U, payload, 13U, frame);
        push_bytes(&t, &huart, frame, 4U); /* header only, never completed */
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_NONE));
        tick += 51U; /* past the 50 ms configured timeout */
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_RESYNC));
        frame_length = build(CMD_PING, 12U, NULL, 0U, frame);
        push_bytes(&t, &huart, frame, frame_length);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_FRAME_RECEIVED));
        assert(transport.receive(transport.context, &data, &length) == STATUS_OK);
        {
            protocol_frame_t decoded;
            assert(protocol_decode_frame(data, length, &decoded) == STATUS_OK);
            assert(decoded.sequence == 12U);
        }
    }

    /* 5. Transmission: busy guard, completion event, and a second response. */
    {
        uint8_t response[8];
        size_t response_length = build(RSP_ACK, 20U, NULL, 0U, response);
        assert(transport.respond(transport.context, response, response_length) == STATUS_OK);
        assert((tx_count == 1) && (tx_len_seen == response_length) &&
              (memcmp(tx_seen, response, response_length) == 0));
        assert(transport.respond(transport.context, response, response_length) == STATUS_BUSY);
        uart_transport_on_tx_complete(&t, &other); /* mismatched handle: ignored */
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_NONE));
        uart_transport_on_tx_complete(&t, &huart);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_RESPONSE_SENT));
        assert(transport.respond(transport.context, response, response_length) == STATUS_OK);
        assert(tx_count == 2);
        uart_transport_on_tx_complete(&t, &huart);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_RESPONSE_SENT));
    }

    /* 6. Error recovery: abort, discard the partial frame, re-arm. */
    {
        int arm_before = rx_arm_count;
        frame_length = build(CMD_PING, 13U, NULL, 0U, frame);
        push_bytes(&t, &huart, frame, 3U); /* partial: no complete header yet */
        uart_transport_on_error(&t, &other); /* mismatched handle: ignored */
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_NONE));
        uart_transport_on_error(&t, &huart);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_RESYNC));
        assert(rx_arm_count == (arm_before + 1));
        assert((armed_rx_buf == t.dma_buffer) && (armed_rx_size == UART_TRANSPORT_RX_BUFFER_SIZE));
        /* Recovery must also unstick a response left in flight. */
        {
            uint8_t response[8];
            size_t response_length = build(RSP_ACK, 21U, NULL, 0U, response);
            assert(transport.respond(transport.context, response, response_length) == STATUS_OK);
        }
        frame_length = build(CMD_PING, 14U, NULL, 0U, frame);
        push_bytes(&t, &huart, frame, frame_length);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_FRAME_RECEIVED));
    }

    /* 6b. Recovery aborts an in-flight TX and clears tx_busy. */
    {
        uint8_t response[PROTOCOL_FRAME_MIN_SIZE] = {0};
        int before = abort_tx_count;
        uart_transport_on_tx_complete(&t, &huart); /* clear leftover from step 6 */
        assert(uart_transport_send_response(&t, response, sizeof(response)) == STATUS_OK);
        assert(uart_transport_send_response(&t, response, sizeof(response)) == STATUS_BUSY);
        uart_transport_on_error(&t, &huart);
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
               (event == TRANSPORT_EVENT_RESYNC));
        assert(abort_tx_count == before + 1);
        assert(uart_transport_send_response(&t, response, sizeof(response)) == STATUS_OK);
        uart_transport_on_tx_complete(&t, &huart);
        (void)transport.poll(transport.context, &event);
    }

    /* 6c. Resynchronization inside a corrupted-length frame (protocol/README.md):
     *     header A5 80 01 1E + three ACKs arrive in ONE DMA event. The invalid
     *     36-byte attempt is delivered first (so it can be NAKed), then each
     *     ACK on its own poll() call, with no further bytes arriving. */
    {
        uint8_t stream[4U + (3U * 11U)] = { PROTOCOL_SOF, 0x80U, 0x01U, 0x1EU };
        uint8_t ack_payload[5] = { '1', '.', '0', '.', '0' };
        uint8_t ack[PROTOCOL_FRAME_MAX_SIZE];
        size_t ack_length = build(RSP_ACK, 1U, ack_payload, 5U, ack);
        protocol_frame_t decoded;
        int i;
        assert(ack_length == 11U);
        for (i = 0; i < 3; ++i) {
            (void)memcpy(&stream[4U + ((size_t)i * ack_length)], ack, ack_length);
        }
        push_bytes(&t, &huart, stream, sizeof(stream));
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_FRAME_RECEIVED));
        assert(transport.receive(transport.context, &data, &length) == STATUS_OK);
        assert((length == 36U) && (protocol_decode_frame(data, length, &decoded) == STATUS_BAD_CRC));
        assert(decoded.sequence == 1U);
        for (i = 0; i < 3; ++i) {
            tick += 1000U; /* far beyond the timeout: buffered attempts must not be dropped */
            assert((transport.poll(transport.context, &event) == STATUS_OK) &&
                  (event == TRANSPORT_EVENT_FRAME_RECEIVED));
            assert(transport.receive(transport.context, &data, &length) == STATUS_OK);
            assert((length == 11U) && (protocol_decode_frame(data, length, &decoded) == STATUS_OK));
            assert((decoded.command == RSP_ACK) && (decoded.sequence == 1U));
        }
        assert((transport.poll(transport.context, &event) == STATUS_OK) &&
              (event == TRANSPORT_EVENT_NONE));
        assert(stream_parser_is_pending(&t.parser) == 0);
    }

    /* 7. Recovery failure propagates as an I/O error. */
    uart_transport_on_error(&t, &huart);
    abort_fail = 1;
    assert(transport.poll(transport.context, &event) == STATUS_IO_ERROR);
    abort_fail = 0;
    uart_transport_on_error(&t, &huart);
    rx_fail = 1;
    assert(transport.poll(transport.context, &event) == STATUS_IO_ERROR);
    rx_fail = 0;

    puts("uart transport tests passed");
    return 0;
}
