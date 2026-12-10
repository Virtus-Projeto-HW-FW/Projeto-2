#include "app.h"
#include "logger.h"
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
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *huart, const uint8_t *data, uint16_t size)
{
    (void)huart;
    memcpy(s_tx_buf, data, size);
    s_tx_len = size;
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

int main(void)
{
    DMA_HandleTypeDef rx = {0};
    UART_HandleTypeDef huart = {&rx};
    UART_HandleTypeDef uart_log = {0};
    app_config_t config = {&huart, &uart_log};
    protocol_frame_t response;
    assert(app_init(&config) == STATUS_OK);
    assert(armed_huart == &huart);
    response = transaction(&huart, 42U, 1);
    assert(response.command == RSP_NAK && response.sequence == 42U &&
           response.length == 1U && response.payload[0] == PROTOCOL_ERROR_BAD_CRC);
    response = transaction(&huart, 43U, 0);
    assert(response.command == RSP_ACK && response.sequence == 43U);

    /* A request arriving while the previous response is still in flight
     * must be dropped without a fatal status, and the next one must work. */
    {
        protocol_frame_t req = {0};
        uint8_t bytes[PROTOCOL_FRAME_MAX_SIZE];
        size_t length;
        req.command = CMD_PING;
        req.sequence = 50U;
        assert(protocol_encode_frame(&req, bytes, sizeof(bytes), &length) == STATUS_OK);
        push_bytes(&huart, bytes, length);
        assert(app_run() == STATUS_OK); /* response 50 in flight (no TxCplt yet) */
        req.sequence = 51U;
        assert(protocol_encode_frame(&req, bytes, sizeof(bytes), &length) == STATUS_OK);
        push_bytes(&huart, bytes, length);
        assert(app_run() == STATUS_OK); /* BUSY: dropped, not fatal */
        HAL_UART_TxCpltCallback(&huart);
        assert(app_run() == STATUS_OK);
    }
    response = transaction(&huart, 52U, 0);
    assert(response.command == RSP_ACK && response.sequence == 52U);
    HAL_UART_ErrorCallback(&uart_log); /* logger error forwarded, no effect on transport */
    return 0;
}


