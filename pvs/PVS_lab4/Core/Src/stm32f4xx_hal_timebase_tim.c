#include "stm32f4xx_hal.h"

#define TIMEBASE_REGS      TIM7
#define TIMEBASE_IRQ       TIM7_IRQn
#define TIMEBASE_COUNT_HZ  1000000u

static uint32_t timebase_clock(void)
{
    static const uint8_t shift_table[8] = { 0u, 0u, 0u, 0u, 1u, 2u, 3u, 4u };
    uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;
    uint32_t pclk1 = SystemCoreClock >> shift_table[ppre1 & 0x7u];

    return (ppre1 < 4u) ? pclk1 : (pclk1 * 2u);
}

HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
    uint32_t period_us = 1000u * (uint32_t)uwTickFreq;

    if (TickPriority >= (1UL << __NVIC_PRIO_BITS))
    {
        return HAL_ERROR;
    }

    __HAL_RCC_TIM7_CLK_ENABLE();

    TIMEBASE_REGS->CR1  = 0u;
    TIMEBASE_REGS->PSC  = (timebase_clock() / TIMEBASE_COUNT_HZ) - 1u;
    TIMEBASE_REGS->ARR  = period_us - 1u;
    TIMEBASE_REGS->CNT  = 0u;
    TIMEBASE_REGS->EGR  = TIM_EGR_UG;
    TIMEBASE_REGS->SR   = 0u;
    TIMEBASE_REGS->DIER = TIM_DIER_UIE;

    HAL_NVIC_SetPriority(TIMEBASE_IRQ, TickPriority, 0u);
    HAL_NVIC_EnableIRQ(TIMEBASE_IRQ);
    uwTickPrio = TickPriority;

    TIMEBASE_REGS->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
    return HAL_OK;
}

void HAL_SuspendTick(void)
{
    TIMEBASE_REGS->DIER &= ~TIM_DIER_UIE;
}

void HAL_ResumeTick(void)
{
    TIMEBASE_REGS->DIER |= TIM_DIER_UIE;
}

void TIM7_IRQHandler(void)
{
    if ((TIMEBASE_REGS->SR & TIM_SR_UIF) != 0u)
    {
        TIMEBASE_REGS->SR = ~TIM_SR_UIF;
        HAL_IncTick();
    }
}
