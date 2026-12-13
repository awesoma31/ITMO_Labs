#ifndef FAKE_MAIN_H
#define FAKE_MAIN_H
#include <stdint.h>
uint32_t HAL_GetTick(void);
void     fake_set_tick(uint32_t t);
void     fake_advance(uint32_t ms);
#endif
