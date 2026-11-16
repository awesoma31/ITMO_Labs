#ifndef DISPLAY_TASK_H
#define DISPLAY_TASK_H

#include <stdint.h>

#define DISPLAY_FRAME_PERIOD_MS 40u

void display_task_start(uint32_t priority);

extern volatile uint32_t display_fps;

#endif
