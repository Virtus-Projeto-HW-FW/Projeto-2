/**
 * @file app.c
 * @brief Application wiring: UART command reception, dispatch and logging.
 * @author Project team
 * @date 2026-12-09
 * @version 2.0
 */
#include "app.h"

#include "command_handler.h"
#include "logger.h"
#include "uart_transport.h"

/* Matches COMMAND_HANDLER_VERSION reported by CMD_PING/CMD_GET_INFO. */
#define APP_FIRMWARE_VERSION "1.0.0"

static command_handler_state_t s_handler_state;
static command_handler_t s_handler;
static uart_transport_t s_uart;
static transport_t s_transport;

/* The HAL only allows one definition of each weak callback per project
 * (see shared-platform/firmware/README.md "Migração de nomes"/callback
 * duplication rule); HAL_UART_TxCpltCallback fires for both USART1 (this
 * transport) and USART2 (the logger), so this single definition forwards
 * to both owners, each of which checks the handle before acting. */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    uart_transport_on_rx_event(&s_uart, huart, Size);
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    log_on_tx_complete(huart);
    uart_transport_on_tx_complete(&s_uart, huart);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    log_on_error(huart);
    uart_transport_on_error(&s_uart, huart);
}

status_t app_init(const app_config_t *config)
{
    uart_transport_config_t uart_config;
    status_t status;
    if ((config == NULL) || (config->huart == NULL) || (config->huart_log == NULL)) {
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
    uart_config.huart = config->huart;
    uart_config.incomplete_frame_timeout_ms = 0U;
    status = uart_transport_init(&s_uart, &uart_config);
    if (status != STATUS_OK) {
        LOG_ERROR("UART init failed: %d", (int)status);
        return status;
    }
    s_transport = uart_transport_interface(&s_uart);
    LOG_INFO("BOOT fw=%s", APP_FIRMWARE_VERSION);
    return STATUS_OK;
}

status_t app_run(void)
{
    transport_event_t event;
    const uint8_t *rx;
    size_t rx_length;
    size_t tx_length;
    protocol_frame_t request = {0};
    protocol_frame_t response;
    uint8_t tx[PROTOCOL_FRAME_MAX_SIZE];
    status_t status = s_transport.poll(s_transport.context, &event);
    if (status != STATUS_OK) {
        LOG_ERROR("UART poll failed: %d", (int)status);
        return status;
    }
    if (event == TRANSPORT_EVENT_RESYNC) {
        LOG_WARN("UART resync");
    } else if (event == TRANSPORT_EVENT_FRAME_RECEIVED) {
        status = s_transport.receive(s_transport.context, &rx, &rx_length);
        if (status != STATUS_OK) {
            LOG_ERROR("UART receive failed: %d", (int)status);
            return status;
        }
        status = protocol_decode_frame(rx, rx_length, &request);
        if (status == STATUS_BAD_CRC) {
            status = command_handler_error(request.sequence, PROTOCOL_ERROR_BAD_CRC, &response);
        } else if (status == STATUS_BAD_LENGTH) {
            status = command_handler_error(request.sequence, PROTOCOL_ERROR_BAD_LENGTH, &response);
        } else if (status == STATUS_OK) {
            status = command_handler_process(&s_handler, &request, &response);
        }
        if (status == STATUS_OK) {
            status = protocol_encode_frame(&response, tx, sizeof(tx), &tx_length);
        }
        if (status == STATUS_OK) {
            status = s_transport.respond(s_transport.context, tx, tx_length);
            if (status == STATUS_BUSY) {
                /* Host sent a new request before the previous response
                 * finished: drop this response, keep running. */
                LOG_WARN("UART TX busy, response dropped seq=%u", (unsigned int)request.sequence);
                log_service();
                return STATUS_OK;
            }
        }
        if (status != STATUS_OK) {
            LOG_ERROR("UART response failed: %d", (int)status);
            return status;
        }
        LOG_INFO("RX cmd=0x%02x seq=%u -> 0x%02x",
                 (unsigned int)request.command, (unsigned int)request.sequence,
                 (unsigned int)response.command);
    }
    log_service();
    return STATUS_OK;
}
