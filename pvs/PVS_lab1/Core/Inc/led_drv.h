#ifndef LED_DRV_H
#define LED_DRV_H

#include <stdbool.h>

typedef enum
{
    LED_GREEN = 0,
    LED_RED,
    LED_YELLOW,
    LED_COUNT
} led_t;

void led_init(void);
void led_set(led_t led, bool on);
void led_toggle(led_t led);
bool led_is_on(led_t led);
void led_all_off(void);

#endif /* LED_DRV_H */
