/**
 * @file app_timer.c
 * @brief 1000 ms periodic tick on TIM6. See app_timer.h.
 * @author Project team
 * @date 2026-12-11
 * @version 1.0
 */
#include "app_timer.h"

#include "stm32g4xx_hal.h"

/* Counter clock 10 kHz: PSC = timer_clock / 10000 - 1, ARR = period * 10 - 1. */
#define APP_TIMER_COUNTER_HZ 10000U
#define APP_TIMER_IRQ_PRIORITY 6U /* below USART1 (5) and DMA RX (1); ISR is trivial. */

/* Written only by the ISR, read only by the main loop (32-bit accesses are atomic). */
static volatile uint32_t s_ticks_signaled;
static uint32_t s_ticks_consumed;

void TIM6_DAC_IRQHandler(void)
{
    if ((TIM6->SR & TIM_SR_UIF) != 0U) {
        TIM6->SR = (uint32_t)~TIM_SR_UIF;
        s_ticks_signaled = s_ticks_signaled + 1U;
    }
}

status_t app_timer_start(void)
{
    uint32_t timer_clock = HAL_RCC_GetPCLK1Freq();
    uint32_t prescaler;

    /* Timer kernel clock is doubled when the APB1 prescaler is not 1. */
    if ((RCC->CFGR & RCC_CFGR_PPRE1_2) != 0U) {
        timer_clock *= 2U;
    }
    if (timer_clock < APP_TIMER_COUNTER_HZ) {
        return STATUS_INVALID_VALUE;
    }
    prescaler = (timer_clock / APP_TIMER_COUNTER_HZ) - 1U;
    if (prescaler > 0xFFFFU) {
        return STATUS_INVALID_VALUE;
    }

    __HAL_RCC_TIM6_CLK_ENABLE();
    TIM6->CR1 = 0U;
    TIM6->PSC = prescaler;
    TIM6->ARR = (APP_TIMER_PERIOD_MS * (APP_TIMER_COUNTER_HZ / 1000U)) - 1U;
    TIM6->EGR = TIM_EGR_UG;               /* load PSC/ARR */
    TIM6->SR = 0U;                        /* discard the flag raised by UG */
    s_ticks_consumed = s_ticks_signaled;
    TIM6->DIER = TIM_DIER_UIE;
    NVIC_SetPriority(TIM6_DAC_IRQn, APP_TIMER_IRQ_PRIORITY);
    NVIC_EnableIRQ(TIM6_DAC_IRQn);
    TIM6->CR1 = TIM_CR1_CEN;
    return STATUS_OK;
}

uint8_t app_timer_take_update(void)
{
    uint32_t signaled = s_ticks_signaled;

    if (signaled == s_ticks_consumed) {
        return 0U;
    }
    s_ticks_consumed = signaled;
    return 1U;
}
