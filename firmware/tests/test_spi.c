#include "spi_transport.h"
#include <assert.h>
#include <stdio.h>

static uint32_t tick;
static GPIO_PinState ready;
static int fail_start;
static int fail_abort;
static int starts;

HAL_StatusTypeDef HAL_SPI_TransmitReceive_DMA(SPI_HandleTypeDef *spi, uint8_t *tx,
                                             uint8_t *rx, uint16_t length)
{
    (void)tx;
    (void)rx;
    ++starts;
    if (starts == 2) assert(ready == GPIO_PIN_RESET);
    if (starts == 3) assert(ready == GPIO_PIN_SET);
    if (fail_start) return HAL_ERROR;
    spi->hdmarx->remaining = length;
    spi->hdmatx->remaining = length;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_SPI_Abort(SPI_HandleTypeDef *spi)
{
    (void)spi;
    return fail_abort ? HAL_ERROR : HAL_OK;
}
void HAL_GPIO_WritePin(GPIO_TypeDef *gpio, uint16_t pin, GPIO_PinState value)
{
    (void)gpio;
    (void)pin;
    ready = value;
}
uint32_t HAL_GetTick(void) { return tick; }

int main(void)
{
    DMA_HandleTypeDef rx = {0}, tx = {0};
    SPI_HandleTypeDef spi = {&rx, &tx}, other = {&rx, &tx};
    GPIO_TypeDef gpio = {0};
    spi_transport_config_t config = {&spi, &gpio, 1U, 50U};
    spi_transport_t slave;
    transport_t transport;
    transport_event_t event;
    const uint8_t *data;
    size_t length;
    uint8_t response[PROTOCOL_FRAME_SIZE] = {0};
    assert(spi_transport_init(&slave, &config) == STATUS_OK);
    transport = spi_transport_interface(&slave);
    assert(ready == GPIO_PIN_RESET && starts == 1);
    spi_transport_on_complete(&slave, &other);
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_NONE);
    spi_transport_on_complete(&slave, &spi);
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_FRAME_RECEIVED);
    assert(transport.receive(transport.context, &data, &length) == STATUS_OK && length == sizeof(response));
    assert(transport.respond(transport.context, response, sizeof(response)) == STATUS_OK);
    assert(ready == GPIO_PIN_SET && starts == 2);
    /* TX DMA may preload the FIFO even before the master clocks a byte. */
    tx.remaining = 36U;
    tick = 100U;
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_NONE);
    tick = 200U;
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_NONE);
    spi_transport_on_complete(&slave, &spi);
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_RESPONSE_SENT);
    assert(ready == GPIO_PIN_RESET && starts == 3);
    rx.remaining = 20U;
    tick = 300U;
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_NONE);
    tick = 351U;
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_RESYNC);
    assert(starts == 4 && ready == GPIO_PIN_RESET);
    spi_transport_on_complete(&slave, &spi);
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_FRAME_RECEIVED);
    assert(transport.respond(transport.context, response, sizeof(response)) == STATUS_OK);
    spi_transport_on_complete(&slave, &spi);
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_RESPONSE_SENT);
    spi_transport_on_error(&slave, &spi);
    assert(transport.poll(transport.context, &event) == STATUS_OK && event == TRANSPORT_EVENT_RESYNC);
    fail_abort = 1;
    spi_transport_on_error(&slave, &spi);
    assert(transport.poll(transport.context, &event) == STATUS_IO_ERROR);
    fail_abort = 0;
    fail_start = 1;
    spi_transport_on_error(&slave, &spi);
    assert(transport.poll(transport.context, &event) == STATUS_IO_ERROR);
    puts("spi tests passed");
    return 0;
}
