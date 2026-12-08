/**
 * @file app.h
 * @brief Application wiring: SPI command reception, dispatch and logging.
 * @author Project team
 * @date 2026-11-30
 * @version 1.0
 *
 * @note Project-specific orchestration, not a reusable library: it wires
 *       together protocol/command_handler/spi_transport/logger for THIS board's
 *       concrete handles and pins. See shared-platform/firmware/README.md.
 */
#ifndef APP_H
#define APP_H

#include "protocol.h"
#include "stm32g4xx_hal.h"

/** @brief Hardware handles the application layer is wired to. */
typedef struct {
    SPI_HandleTypeDef *hspi;       /**< SPI1 slave handle. */
    GPIO_TypeDef *ready_port;      /**< READY output port. */
    uint16_t ready_pin;            /**< READY output pin. */
    UART_HandleTypeDef *huart_log; /**< UART used as the log monitor. */
} app_config_t;

/**
 * @brief Initialize logging and the SPI slave transport, and arm the first
 *        reception. Call once after all MX_*_Init() functions have run.
 * @param config Hardware handles; copied internally.
 * @return Operation status.
 */
status_t app_init(const app_config_t *config);

/**
 * @brief Run one non-blocking iteration: poll SPI, dispatch a received
 *        command, log the exchange, and drain the log ring buffer.
 *        Call every main-loop iteration. Returns transport errors to the caller.
 */
status_t app_run(void);

#endif
