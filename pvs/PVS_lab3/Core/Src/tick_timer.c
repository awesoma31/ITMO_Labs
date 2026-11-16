#include "tick_timer.h"

#include "stm32f4xx.h"

#define TICK_TIMER_REGS        TIM6
#define TICK_TIMER_IRQ         TIM6_DAC_IRQn
#define TICK_TIMER_IRQ_PRIO    5u
#define TICK_TIMER_COUNT_HZ    10000u

static volatile uint32_t pending_ticks;
static volatile uint32_t overruns;

static uint32_t tick_timer_clock(void)
{
    static const uint8_t shift_table[8] = { 0u, 0u, 0u, 0u, 1u, 2u, 3u, 4u };
    uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;
    uint32_t pclk1 = SystemCoreClock >> shift_table[ppre1 & 0x7u];

    return (ppre1 < 4u) ? pclk1 : (pclk1 * 2u);
}

void TIM6_DAC_IRQHandler(void)
{
    if ((TICK_TIMER_REGS->SR & TIM_SR_UIF) != 0u)
    {
        TICK_TIMER_REGS->SR = ~TIM_SR_UIF;

        if (pending_ticks != 0u)
        {
            overruns++;
        }

        pending_ticks++;
    }
}

void tick_timer_init(uint32_t period_ms)
{
    uint32_t reload = (TICK_TIMER_COUNT_HZ / 1000u) * period_ms;

    if (reload == 0u || reload > 0x10000u)
    {
        reload = 0x10000u;
    }

    pending_ticks = 0u;
    overruns      = 0u;

    RCC->APB1ENR |= RCC_APB1ENR_TIM6EN;
    (void)RCC->APB1ENR;

    TICK_TIMER_REGS->CR1  = 0u;
    TICK_TIMER_REGS->PSC  = (tick_timer_clock() / TICK_TIMER_COUNT_HZ) - 1u;
    TICK_TIMER_REGS->ARR  = reload - 1u;
    TICK_TIMER_REGS->CNT  = 0u;
    TICK_TIMER_REGS->EGR  = TIM_EGR_UG;
    TICK_TIMER_REGS->SR   = 0u;
    TICK_TIMER_REGS->DIER = TIM_DIER_UIE;

    NVIC_SetPriority(TICK_TIMER_IRQ, TICK_TIMER_IRQ_PRIO);
    NVIC_ClearPendingIRQ(TICK_TIMER_IRQ);
    NVIC_EnableIRQ(TICK_TIMER_IRQ);

    TICK_TIMER_REGS->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

bool tick_timer_take(void)
{
    bool taken = false;

    __disable_irq();
    if (pending_ticks > 0u)
    {
        pending_ticks = 0u;
        taken = true;
    }
    __enable_irq();

    return taken;
}

uint32_t tick_timer_overruns(void)
{
    return overruns;
}
