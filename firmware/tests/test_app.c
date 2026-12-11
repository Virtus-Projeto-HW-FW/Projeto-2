#include "app.h"
#include "app_timer.h"
#include "logger.h"
#include "sensor_sim.h"
#include "uart_transport.h"
#include <assert.h>
#include <string.h>

static UART_HandleTypeDef *armed_huart;
static uint8_t *armed_rx_buf;
static size_t s_write_pos;
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size);
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart);
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart);
HAL_StatusTypeDef HAL_UARTEx_ReceiveToIdle_DMA(UART_HandleTypeDef *huart, uint8_t *data, uint16_t size)
{
    (void)size;
    armed_huart = huart;
    armed_rx_buf = data;
    s_write_pos = 0U;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *huart) { (void)huart; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_AbortTransmit(UART_HandleTypeDef *huart) { (void)huart; return HAL_OK; }
static uint8_t s_tx_buf[64];
static uint16_t s_tx_len;
static unsigned int s_tx_count;

/* Host-side stand-in for app_timer.c (TIM6 registers): emulates the ISR
 * counter; one pending indication is consumed per call, like the real one. */
static unsigned int s_timer_pending;
static unsigned int s_timer_started;
status_t app_timer_start(void) { ++s_timer_started; return STATUS_OK; }
uint8_t app_timer_take_update(void)
{
    if (s_timer_pending == 0U) { return 0U; }
    s_timer_pending = 0U;
    return 1U;
}
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *huart, const uint8_t *data, uint16_t size)
{
    (void)huart;
    memcpy(s_tx_buf, data, size);
    s_tx_len = size;
    ++s_tx_count;
    return HAL_OK;
}
uint32_t HAL_GetTick(void) { return 0U; }
status_t log_init(UART_HandleTypeDef *uart) { (void)uart; return STATUS_OK; }
status_t log_write(log_severity_t level, const char *format, ...)
{
    (void)level; (void)format; return STATUS_OK;
}
void log_service(void) {}
void log_on_tx_complete(UART_HandleTypeDef *huart) { (void)huart; }
void log_on_error(UART_HandleTypeDef *huart) { (void)huart; }

/* Mirrors a real circular DMA buffer: each call appends starting at the
 * position the previous one left off, never resetting to the start. */
static void push_bytes(UART_HandleTypeDef *huart, const uint8_t *data, size_t length)
{
    size_t i;
    for (i = 0U; i < length; ++i) {
        armed_rx_buf[(s_write_pos + i) % UART_TRANSPORT_RX_BUFFER_SIZE] = data[i];
    }
    s_write_pos = (s_write_pos + length) % UART_TRANSPORT_RX_BUFFER_SIZE;
    HAL_UARTEx_RxEventCallback(huart, (uint16_t)s_write_pos);
}

static protocol_frame_t transaction(UART_HandleTypeDef *huart, uint8_t sequence, int corrupt)
{
    protocol_frame_t request = {0}, response;
    uint8_t bytes[PROTOCOL_FRAME_MAX_SIZE];
    size_t length;
    request.command = CMD_PING;
    request.sequence = sequence;
    assert(protocol_encode_frame(&request, bytes, sizeof(bytes), &length) == STATUS_OK);
    if (corrupt) bytes[4] ^= 1U;
    push_bytes(huart, bytes, length);
    assert(app_run() == STATUS_OK);
    assert(protocol_decode_frame(s_tx_buf, s_tx_len, &response) == STATUS_OK);
    HAL_UART_TxCpltCallback(huart);
    assert(app_run() == STATUS_OK); /* drains TRANSPORT_EVENT_RESPONSE_SENT, a no-op for app.c */
    return response;
}

static int in_range(float v, float min, float max) { return (v >= min) && (v <= max); }

static protocol_sensors_t decode_sensors(const protocol_frame_t *frame)
{
    protocol_sensors_t v;
    assert(frame->length == PROTOCOL_SENSORS_SIZE);
    assert(protocol_decode_float(&frame->payload[0], &v.current) == STATUS_OK);
    assert(protocol_decode_float(&frame->payload[4], &v.temperature) == STATUS_OK);
    assert(protocol_decode_float(&frame->payload[8], &v.photodetector1) == STATUS_OK);
    assert(protocol_decode_float(&frame->payload[12], &v.photodetector2) == STATUS_OK);
    assert(in_range(v.current, SENSOR_SIM_CURRENT_MIN, SENSOR_SIM_CURRENT_MAX));
    assert(in_range(v.temperature, SENSOR_SIM_TEMPERATURE_MIN, SENSOR_SIM_TEMPERATURE_MAX));
    assert(in_range(v.photodetector1, SENSOR_SIM_PHOTODETECTOR_MIN, SENSOR_SIM_PHOTODETECTOR_MAX));
    assert(in_range(v.photodetector2, SENSOR_SIM_PHOTODETECTOR_MIN, SENSOR_SIM_PHOTODETECTOR_MAX));
    return v;
}

static void push_request(UART_HandleTypeDef *huart, uint8_t command, uint8_t sequence)
{
    protocol_frame_t req = {0};
    uint8_t bytes[PROTOCOL_FRAME_MAX_SIZE];
    size_t length;
    req.command = command;
    req.sequence = sequence;
    assert(protocol_encode_frame(&req, bytes, sizeof(bytes), &length) == STATUS_OK);
    push_bytes(huart, bytes, length);
}

static protocol_frame_t last_tx(void)
{
    protocol_frame_t f;
    assert(protocol_decode_frame(s_tx_buf, s_tx_len, &f) == STATUS_OK);
    return f;
}

static void tx_complete(UART_HandleTypeDef *huart)
{
    HAL_UART_TxCpltCallback(huart);
    assert(app_run() == STATUS_OK);
}

/* GET_SENSORS, spontaneous telemetry, coalescing and response priority. */
static void sensors_and_telemetry(UART_HandleTypeDef *huart)
{
    protocol_frame_t f;
    protocol_sensors_t first, again, telemetry, later;
    unsigned int count;

    /* Measurements are valid before the first tick; GET_SENSORS does not acquire. */
    push_request(huart, CMD_GET_SENSORS, 90U);
    assert(app_run() == STATUS_OK);
    f = last_tx();
    assert(f.command == RSP_DATA && f.sequence == 90U);
    first = decode_sensors(&f);
    tx_complete(huart);
    push_request(huart, CMD_GET_SENSORS, 91U);
    assert(app_run() == STATUS_OK);
    f = last_tx();
    again = decode_sensors(&f);
    assert(again.current == first.current && again.photodetector2 == first.photodetector2);
    tx_complete(huart);

    /* A tick sends one TELEMETRY (seq 0, no request) with newly generated values. */
    count = s_tx_count;
    s_timer_pending = 1U;
    assert(app_run() == STATUS_OK);
    assert(s_tx_count == count + 1U);
    f = last_tx();
    assert(f.command == RSP_TELEMETRY && f.sequence == PROTOCOL_TELEMETRY_SEQUENCE);
    telemetry = decode_sensors(&f);
    assert(telemetry.current != first.current);
    tx_complete(huart);
    assert(s_tx_count == count + 1U); /* nothing further without another tick */

    /* GET_SENSORS now returns exactly what the telemetry carried. */
    push_request(huart, CMD_GET_SENSORS, 92U);
    assert(app_run() == STATUS_OK);
    f = last_tx();
    assert(f.command == RSP_DATA && f.sequence == 92U);
    again = decode_sensors(&f);
    assert(again.current == telemetry.current && again.temperature == telemetry.temperature &&
           again.photodetector1 == telemetry.photodetector1 &&
           again.photodetector2 == telemetry.photodetector2);
    tx_complete(huart);

    /* Busy transport: telemetry waits (one only); a command response that
     * arrives meanwhile is sent first; the telemetry then carries the latest. */
    push_request(huart, CMD_PING, 93U);
    assert(app_run() == STATUS_OK);              /* ACK 93 in flight */
    count = s_tx_count;
    s_timer_pending = 1U;
    assert(app_run() == STATUS_OK);              /* tick 1: telemetry pending, BUSY */
    s_timer_pending = 1U;
    assert(app_run() == STATUS_OK);              /* tick 2: coalesced */
    push_request(huart, CMD_PING, 94U);
    assert(app_run() == STATUS_OK);              /* response 94 held */
    assert(s_tx_count == count);
    assert(last_tx().sequence == 93U);
    tx_complete(huart);                          /* 93 done -> held response 94 first */
    assert(s_tx_count == count + 1U);
    f = last_tx();
    assert(f.command == RSP_ACK && f.sequence == 94U);
    tx_complete(huart);                          /* 94 done -> single pending telemetry */
    assert(s_tx_count == count + 2U);
    f = last_tx();
    assert(f.command == RSP_TELEMETRY && f.sequence == PROTOCOL_TELEMETRY_SEQUENCE);
    later = decode_sensors(&f);
    assert(later.current != telemetry.current);
    tx_complete(huart);
    assert(app_run() == STATUS_OK);
    assert(s_tx_count == count + 2U);            /* exactly one telemetry for two ticks */

    /* Request IDs of spontaneous/response types are not commands. */
    push_request(huart, RSP_TELEMETRY, 95U);
    assert(app_run() == STATUS_OK);
    f = last_tx();
    assert(f.command == RSP_NAK && f.sequence == 95U && f.payload[0] == PROTOCOL_ERROR_UNKNOWN_CMD);
    tx_complete(huart);
}

int main(void)
{
    DMA_HandleTypeDef rx = {0};
    UART_HandleTypeDef huart = {&rx};
    UART_HandleTypeDef uart_log = {0};
    app_config_t config = {&huart, &uart_log};
    protocol_frame_t response;
    assert(app_init(&config) == STATUS_OK);
    assert(armed_huart == &huart);
    assert(s_timer_started == 1U);
    response = transaction(&huart, 42U, 1);
    assert(response.command == RSP_NAK && response.sequence == 42U &&
           response.length == 1U && response.payload[0] == PROTOCOL_ERROR_BAD_CRC);
    response = transaction(&huart, 43U, 0);
    assert(response.command == RSP_ACK && response.sequence == 43U);

    /* Invalid declared length (> 32): NAK 02 echoing the header's sequence,
     * and the next valid request is still served. */
    {
        uint8_t bad_header[4] = { PROTOCOL_SOF, CMD_PING, 60U, 0x21U };
        push_bytes(&huart, bad_header, sizeof(bad_header));
        assert(app_run() == STATUS_OK);
        assert(protocol_decode_frame(s_tx_buf, s_tx_len, &response) == STATUS_OK);
        assert(response.command == RSP_NAK && response.sequence == 60U &&
               response.length == 1U && response.payload[0] == PROTOCOL_ERROR_BAD_LENGTH);
        HAL_UART_TxCpltCallback(&huart);
        assert(app_run() == STATUS_OK);
    }
    response = transaction(&huart, 61U, 0);
    assert(response.command == RSP_ACK && response.sequence == 61U);

    /* Corrupted plausible length in front of three valid PINGs sent in one
     * burst: NAK 01 for the bogus attempt, then an ACK for each PING. */
    {
        uint8_t stream[4U + (3U * PROTOCOL_OVERHEAD)] = { PROTOCOL_SOF, CMD_PING, 70U, 14U };
        protocol_frame_t ping = {0};
        size_t length;
        uint8_t seq;
        for (seq = 0U; seq < 3U; ++seq) {
            ping.command = CMD_PING;
            ping.sequence = (uint8_t)(71U + seq);
            assert(protocol_encode_frame(&ping, &stream[4U + ((size_t)seq * PROTOCOL_OVERHEAD)],
                                         PROTOCOL_OVERHEAD, &length) == STATUS_OK);
        }
        push_bytes(&huart, stream, sizeof(stream));
        assert(app_run() == STATUS_OK);
        assert(protocol_decode_frame(s_tx_buf, s_tx_len, &response) == STATUS_OK);
        assert(response.command == RSP_NAK && response.sequence == 70U &&
               response.payload[0] == PROTOCOL_ERROR_BAD_CRC);
        for (seq = 0U; seq < 3U; ++seq) {
            HAL_UART_TxCpltCallback(&huart);
            assert(app_run() == STATUS_OK); /* RESPONSE_SENT */
            assert(app_run() == STATUS_OK); /* next buffered frame, no new bytes needed */
            assert(protocol_decode_frame(s_tx_buf, s_tx_len, &response) == STATUS_OK);
            assert(response.command == RSP_ACK && response.sequence == (uint8_t)(71U + seq));
        }
        HAL_UART_TxCpltCallback(&huart);
        assert(app_run() == STATUS_OK);
    }

    /* A request arriving while the previous response is still in flight is
     * held in the single pending slot and sent when the transport is free;
     * a third one, with the slot still occupied, is dropped (not fatal). */
    {
        protocol_frame_t req = {0};
        uint8_t bytes[PROTOCOL_FRAME_MAX_SIZE];
        size_t length;
        unsigned int before = s_tx_count;
        req.command = CMD_PING;
        req.sequence = 50U;
        assert(protocol_encode_frame(&req, bytes, sizeof(bytes), &length) == STATUS_OK);
        push_bytes(&huart, bytes, length);
        assert(app_run() == STATUS_OK); /* response 50 in flight (no TxCplt yet) */
        req.sequence = 51U;
        assert(protocol_encode_frame(&req, bytes, sizeof(bytes), &length) == STATUS_OK);
        push_bytes(&huart, bytes, length);
        assert(app_run() == STATUS_OK); /* BUSY: held */
        req.sequence = 53U;
        assert(protocol_encode_frame(&req, bytes, sizeof(bytes), &length) == STATUS_OK);
        push_bytes(&huart, bytes, length);
        assert(app_run() == STATUS_OK); /* slot occupied: dropped, not fatal */
        assert(s_tx_count == before + 1U);
        assert(protocol_decode_frame(s_tx_buf, s_tx_len, &response) == STATUS_OK);
        assert(response.sequence == 50U);
        HAL_UART_TxCpltCallback(&huart);
        assert(app_run() == STATUS_OK); /* RESPONSE_SENT; held response 51 goes out */
        assert(s_tx_count == before + 2U);
        assert(protocol_decode_frame(s_tx_buf, s_tx_len, &response) == STATUS_OK);
        assert(response.command == RSP_ACK && response.sequence == 51U);
        HAL_UART_TxCpltCallback(&huart);
        assert(app_run() == STATUS_OK);
        assert(s_tx_count == before + 2U); /* 53 was dropped */
    }
    response = transaction(&huart, 52U, 0);
    assert(response.command == RSP_ACK && response.sequence == 52U);
    sensors_and_telemetry(&huart);
    HAL_UART_ErrorCallback(&uart_log); /* logger error forwarded, no effect on transport */
    return 0;
}


