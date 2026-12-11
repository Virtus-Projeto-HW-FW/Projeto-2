/**
 * @file app.h
 * @brief Application wiring: UART command reception, dispatch, simulated
 *        sensor telemetry and logging.
 * @author Project team
 * @date 2026-12-11
 * @version 2.1
 *
 * @note Project-specific orchestration, not a reusable library: it wires
 *       together protocol/command_handler/uart_transport/logger for THIS
 *       board's concrete handles. See shared-platform/firmware/README.md.
 *       The command/control-loop transport was migrated from SPI to UART;
 *       spi_transport remains available and buildable in shared-platform
 *       for projects that still need it, but this application no longer
 *       uses it.
 *
 * Every 1000 ms (TIM6, see app_timer.h) the simulated measurements
 * (sensor_sim.h) are refreshed and sent as one TELEMETRY frame (0x83,
 * sequence 0) through the same transport/TX buffer as command responses. A
 * response that finds the transmitter busy is held in a single slot and
 * always goes out before a pending telemetry; at most one telemetry is
 * pending and it carries the latest measurements when it is finally sent.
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
/* app_init also initializes the simulated measurements (before reception is
 * armed) and starts the 1000 ms timer. */

/**
 * @brief Run one non-blocking iteration: poll the UART transport, dispatch
 *        a received command, consume a timer tick (update measurements,
 *        schedule telemetry), start a pending transmission when the
 *        transmitter is free, log the exchange, and drain the log ring
 *        buffer. Call every main-loop iteration. Returns transport errors
 *        to the caller.
 */
status_t app_run(void);

#endif
