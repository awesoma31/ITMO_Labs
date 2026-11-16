#ifndef TICK_TIMER_H
#define TICK_TIMER_H

#include <stdbool.h>
#include <stdint.h>

void     tick_timer_init(uint32_t period_ms);
bool     tick_timer_take(void);
uint32_t tick_timer_overruns(void);

#endif
