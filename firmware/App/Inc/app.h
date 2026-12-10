/**
 * @file app.h
 * @brief Application wiring: UART command reception, dispatch and logging.
 * @author Project team
 * @date 2026-12-09
 * @version 2.0
 *
 * @note Project-specific orchestration, not a reusable library: it wires
 *       together protocol/command_handler/uart_transport/logger for THIS
 *       board's concrete handles. See shared-platform/firmware/README.md.
 *       The command/control-loop transport was migrated from SPI to UART;
 *       spi_transport remains available and buildable in shared-platform
 *       for projects that still need it, but this application no longer
 *       uses it.
 */
#ifndef APP_H
#define APP_H

#include "protocol.h"
#include "stm32g4xx_hal.h"

/** @brief Hardware handles the application layer is wired to. */
typedef struct {
    UART_HandleTypeDef *huart;      /**< USART1: command/control-loop protocol transport. */
    UART_HandleTypeDef *huart_log;  /**< USART2 (ST-LINK VCP): log monitor only. */
} app_config_t;

/**
 * @brief Initialize logging and the UART transport, and arm the first
 *        reception. Call once after all MX_*_Init() functions have run.
 * @param config Hardware handles; copied internally.
 * @return Operation status.
 */
status_t app_init(const app_config_t *config);

/**
 * @brief Run one non-blocking iteration: poll the UART transport, dispatch
 *        a received command, log the exchange, and drain the log ring
 *        buffer. Call every main-loop iteration. Returns transport errors
 *        to the caller.
 */
status_t app_run(void);

#endif
