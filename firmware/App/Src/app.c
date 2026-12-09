#include "app.h"

#include "command_handler.h"
#include "logger.h"
#include "spi_transport.h"

/* Matches COMMAND_HANDLER_VERSION reported by CMD_PING/CMD_GET_INFO. */
#define APP_FIRMWARE_VERSION "1.0.0"

static command_handler_state_t s_handler_state;
static command_handler_t s_handler;
static spi_transport_t s_spi;
static transport_t s_transport;

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi)
{
    spi_transport_on_complete(&s_spi, hspi);
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi)
{
    spi_transport_on_error(&s_spi, hspi);
}

status_t app_init(const app_config_t *config)
{
    spi_transport_config_t spi_config;
    status_t status;
    if ((config == NULL) || (config->hspi == NULL) || (config->ready_port == NULL) ||
        (config->huart_log == NULL)) {
        return STATUS_INVALID_ARGUMENT;
    }
    status = log_init(config->huart_log);
    if (status != STATUS_OK) {
        return status;
    }
    status = command_handler_init(&s_handler, &s_handler_state);
    if (status != STATUS_OK) {
        LOG_ERROR("Command handler init failed: %d", (int)status);
        return status;
    }
    spi_config.hspi = config->hspi;
    spi_config.ready_port = config->ready_port;
    spi_config.ready_pin = config->ready_pin;
    spi_config.stall_timeout_ms = 0U;
    status = spi_transport_init(&s_spi, &spi_config);
    if (status != STATUS_OK) {
        LOG_ERROR("SPI init failed: %d", (int)status);
        return status;
    }
    s_transport = spi_transport_interface(&s_spi);
    LOG_INFO("BOOT fw=%s", APP_FIRMWARE_VERSION);
    return STATUS_OK;
}

status_t app_run(void)
{
    transport_event_t event;
    const uint8_t *rx;
    size_t length;
    protocol_frame_t request = {0};
    protocol_frame_t response;
    uint8_t tx[PROTOCOL_FRAME_SIZE];
    status_t status = s_transport.poll(s_transport.context, &event);
    if (status != STATUS_OK) {
        LOG_ERROR("SPI poll failed: %d", (int)status);
        return status;
    }
    if (event == TRANSPORT_EVENT_RESYNC) {
        LOG_WARN("SPI resync");
    } else if (event == TRANSPORT_EVENT_FRAME_RECEIVED) {
        status = s_transport.receive(s_transport.context, &rx, &length);
        if (status != STATUS_OK) {
            LOG_ERROR("SPI receive failed: %d", (int)status);
            return status;
        }
        status = protocol_decode(rx, length, &request);
        if (status == STATUS_BAD_CRC) {
            status = command_handler_error(request.sequence, PROTOCOL_ERROR_BAD_CRC, &response);
        } else if (status == STATUS_BAD_LENGTH) {
            status = command_handler_error(request.sequence, PROTOCOL_ERROR_BAD_LENGTH, &response);
        } else if (status == STATUS_OK) {
            status = command_handler_process(&s_handler, &request, &response);
        }
        if (status == STATUS_OK) {
            status = protocol_encode(&response, tx, sizeof(tx));
        }
        if (status == STATUS_OK) {
            status = s_transport.respond(s_transport.context, tx, sizeof(tx));
        }
        if (status != STATUS_OK) {
            LOG_ERROR("SPI response failed: %d", (int)status);
            return status;
        }
        LOG_INFO("RX cmd=0x%02x seq=%u -> 0x%02x",
                 (unsigned int)request.command, (unsigned int)request.sequence,
                 (unsigned int)response.command);
    }
    log_service();
    return STATUS_OK;
}
