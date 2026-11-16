#ifndef OLED_DRV_H
#define OLED_DRV_H

#include <stdbool.h>
#include <stdint.h>

#define OLED_WIDTH        128u
#define OLED_HEIGHT       64u
#define OLED_PAGES        (OLED_HEIGHT / 8u)
#define OLED_BUFFER_SIZE  (OLED_WIDTH * OLED_PAGES)

bool oled_init(void);
bool oled_is_ready(void);
bool oled_is_busy(void);

bool oled_present(const uint8_t frame[OLED_BUFFER_SIZE]);
void oled_task(void);

#endif
