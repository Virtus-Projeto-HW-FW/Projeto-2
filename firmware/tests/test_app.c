#include "app.h"
#include "logger.h"
#include <assert.h>
#include <string.h>

static uint8_t *dma_tx;
static uint8_t *dma_rx;
static GPIO_PinState ready;
void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi);
void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi);
HAL_StatusTypeDef HAL_SPI_TransmitReceive_DMA(SPI_HandleTypeDef *spi, uint8_t *tx,
                                             uint8_t *rx, uint16_t length)
{
    spi->hdmarx->remaining = length;
    spi->hdmatx->remaining = length;
    dma_tx = tx;
    dma_rx = rx;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SPI_Abort(SPI_HandleTypeDef *spi) { (void)spi; return HAL_OK; }
void HAL_GPIO_WritePin(GPIO_TypeDef *gpio, uint16_t pin, GPIO_PinState value)
{
    (void)gpio; (void)pin; ready = value;
}
uint32_t HAL_GetTick(void) { return 0U; }
status_t log_init(UART_HandleTypeDef *uart) { (void)uart; return STATUS_OK; }
status_t log_write(log_severity_t level, const char *format, ...)
{
    (void)level; (void)format; return STATUS_OK;
}
void log_service(void) {}

static protocol_frame_t transaction(SPI_HandleTypeDef *spi, uint8_t sequence, int corrupt)
{
    protocol_frame_t request = {0}, response;
    uint8_t bytes[PROTOCOL_FRAME_SIZE];
    request.command = CMD_PING;
    request.sequence = sequence;
    assert(protocol_encode(&request, bytes, sizeof(bytes)) == STATUS_OK);
    if (corrupt) bytes[4] ^= 1U;
    memcpy(dma_rx, bytes, sizeof(bytes));
    HAL_SPI_TxRxCpltCallback(spi);
    assert(app_run() == STATUS_OK && ready == GPIO_PIN_SET);
    assert(protocol_decode(dma_tx, sizeof(bytes), &response) == STATUS_OK);
    HAL_SPI_TxRxCpltCallback(spi);
    assert(app_run() == STATUS_OK && ready == GPIO_PIN_RESET);
    return response;
}

int main(void)
{
    DMA_HandleTypeDef rx = {0}, tx = {0};
    SPI_HandleTypeDef spi = {&rx, &tx};
    UART_HandleTypeDef uart = {0};
    GPIO_TypeDef gpio = {0};
    app_config_t config = {&spi, &gpio, 1U, &uart};
    protocol_frame_t response;
    assert(app_init(&config) == STATUS_OK);
    response = transaction(&spi, 42U, 1);
    assert(response.command == RSP_NAK && response.sequence == 42U &&
           response.length == 1U && response.payload[0] == PROTOCOL_ERROR_BAD_CRC);
    response = transaction(&spi, 43U, 0);
    assert(response.command == RSP_ACK && response.sequence == 43U);
    return 0;
}
