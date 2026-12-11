/**
 * @file app_timer.h
 * @brief 1000 ms periodic tick (TIM6) used to schedule sensor updates.
 * @author Project team
 * @date 2026-12-11
 * @version 1.0
 *
 * @note Project/board specific (STM32G431, TIM6 programmed through CMSIS
 *       registers; TIM6 is not configured in the .ioc and the HAL TIM
 *       module is not used). The interrupt handler only increments a
 *       counter; all work happens in the main loop.
 */
#ifndef APP_TIMER_H
#define APP_TIMER_H

#include "protocol.h"

/** @brief Tick period. */
#define APP_TIMER_PERIOD_MS 1000U

/**
 * @brief Configure TIM6 for an update interrupt every @ref APP_TIMER_PERIOD_MS
 *        and start it. Call once, after the system clock is configured.
 * @return STATUS_OK, or STATUS_INVALID_VALUE if the timer clock cannot
 *         produce the period.
 */
status_t app_timer_start(void);

/**
 * @brief Consume the pending-update indication, safe against the timer
 *        interrupt (lock-free: the ISR is the only writer of its counter).
 *        Periods missed while the main loop was busy are coalesced.
 * @return Nonzero if at least one period elapsed since the previous call.
 */
uint8_t app_timer_take_update(void);

#endif
