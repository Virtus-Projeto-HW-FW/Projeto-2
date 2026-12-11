/**
 * @file app.c
 * @brief Application wiring: UART command reception, dispatch and logging.
 * @author Project team
 * @date 2026-12-09
 * @version 2.0
 */
#include "app.h"

#include "app_timer.h"
#include "command_handler.h"
#include "logger.h"
#include "sensor_sim.h"
#include "uart_transport.h"

#include <string.h>

/* Matches COMMAND_HANDLER_VERSION reported by CMD_PING/CMD_GET_INFO. */
#define APP_FIRMWARE_VERSION "1.0.0"

static command_handler_state_t s_handler_state;
static command_handler_t s_handler;
static uart_transport_t s_uart;
static transport_t s_transport;
static sensor_sim_t s_sensors;

/* Single-slot transmit scheduling on top of the transport's one TX buffer:
 * a command response that finds the transport busy waits here and always
 * goes out before telemetry; telemetry is only a flag (it is encoded from the
 * latest measurements when actually sent), so at most one is ever pending. */
static uint8_t s_pending_response[PROTOCOL_FRAME_MAX_SIZE];
static size_t s_pending_response_length;
static uint8_t s_telemetry_pending;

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

static status_t sensors_source(void *context, protocol_sensors_t *sensors)
{
    return sensor_sim_latest((const sensor_sim_t *)context, sensors);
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
    /* Measurements must be valid before the first command can be received. */
    status = sensor_sim_init(&s_sensors, 0U);
    if (status == STATUS_OK) {
        status = command_handler_set_sensor_source(&s_handler_state, sensors_source, &s_sensors);
    }
    if (status != STATUS_OK) {
        LOG_ERROR("Sensor init failed: %d", (int)status);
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
    status = app_timer_start();
    if (status != STATUS_OK) {
        LOG_ERROR("Timer init failed: %d", (int)status);
        return status;
    }
    LOG_INFO("BOOT fw=%s", APP_FIRMWARE_VERSION);
    return STATUS_OK;
}

/** @brief Send the held command response if the transport is free; BUSY is not an error. */
static status_t app_flush_response(void)
{
    status_t status;

    if (s_pending_response_length == 0U) {
        return STATUS_OK;
    }
    status = s_transport.respond(s_transport.context, s_pending_response,
                                 s_pending_response_length);
    if (status == STATUS_BUSY) {
        return STATUS_OK;
    }
    s_pending_response_length = 0U;
    return status;
}

/** @brief Encode and send telemetry from the latest measurements; BUSY keeps it pending. */
static status_t app_send_telemetry(void)
{
    protocol_frame_t frame = {0};
    uint8_t tx[PROTOCOL_FRAME_MAX_SIZE];
    size_t tx_length;
    status_t status;

    frame.command = RSP_TELEMETRY;
    frame.sequence = PROTOCOL_TELEMETRY_SEQUENCE;
    frame.length = PROTOCOL_SENSORS_SIZE;
    status = protocol_encode_sensors(&s_sensors.latest, frame.payload);
    if (status == STATUS_OK) {
        status = protocol_encode_frame(&frame, tx, sizeof(tx), &tx_length);
    }
    if (status == STATUS_OK) {
        status = s_transport.respond(s_transport.context, tx, tx_length);
    }
    if (status == STATUS_BUSY) {
        return STATUS_OK; /* stays pending; retried with the latest values */
    }
    s_telemetry_pending = 0U;
    if (status != STATUS_OK) {
        /* Telemetry is not retransmitted: the next period sends fresh values. */
        LOG_WARN("Telemetry not sent: %d", (int)status);
    }
    return STATUS_OK;
}

static status_t app_service_tx(void)
{
    status_t status;

    if (app_timer_take_update() != 0U) {
        status = sensor_sim_update(&s_sensors);
        if (status != STATUS_OK) {
            LOG_ERROR("Sensor update failed: %d", (int)status);
            return status;
        }
        s_telemetry_pending = 1U; /* coalesces with a still-unsent telemetry */
    }
    status = app_flush_response();
    if (status != STATUS_OK) {
        LOG_ERROR("UART response failed: %d", (int)status);
        return status;
    }
    if (s_pending_response_length != 0U) {
        return STATUS_OK; /* responses always go before telemetry */
    }
    if (s_telemetry_pending != 0U) {
        return app_send_telemetry();
    }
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
            /* An older response may still be held: let it go first. */
            status = app_flush_response();
        }
        if ((status == STATUS_OK) && (s_pending_response_length != 0U)) {
            /* Host sent a new request while the previous response is still
             * waiting for the transport: drop this one, keep running. */
            LOG_WARN("UART TX busy, response dropped seq=%u", (unsigned int)request.sequence);
            log_service();
            return STATUS_OK;
        }
        if (status == STATUS_OK) {
            (void)memcpy(s_pending_response, tx, tx_length);
            s_pending_response_length = tx_length;
            status = app_flush_response(); /* held if the transport is busy */
        }
        if (status != STATUS_OK) {
            LOG_ERROR("UART response failed: %d", (int)status);
            return status;
        }
        LOG_INFO("RX cmd=0x%02x seq=%u -> 0x%02x",
                 (unsigned int)request.command, (unsigned int)request.sequence,
                 (unsigned int)response.command);
    }
    status = app_service_tx();
    if (status != STATUS_OK) {
        return status;
    }
    log_service();
    return STATUS_OK;
}
