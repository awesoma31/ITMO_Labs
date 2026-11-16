#include "led_drv.h"
#include "gpio_drv.h"

#define LED_GPIO_PORT   GPIOD
#define LED_GREEN_PIN   13u
#define LED_YARC_PIN    14u
#define LED_YCRA_PIN    15u

#define LED_GREEN_MASK  (1u << LED_GREEN_PIN)
#define LED_YARC_MASK   (1u << LED_YARC_PIN)
#define LED_YCRA_MASK   (1u << LED_YCRA_PIN)
#define LED_ALL_MASK    (LED_GREEN_MASK | LED_YARC_MASK | LED_YCRA_MASK)

static bool led_state[LED_COUNT];

static void led_apply(void)
{
    uint16_t set_mask = 0u;

    if (led_state[LED_GREEN])
    {
        set_mask |= LED_GREEN_MASK;
    }

    if (led_state[LED_YELLOW])
    {
        set_mask |= LED_YARC_MASK;
    }
    else if (led_state[LED_RED])
    {
        set_mask |= LED_YCRA_MASK;
    }

    gpio_drv_write_masked(LED_GPIO_PORT, set_mask, (uint16_t)(LED_ALL_MASK & ~set_mask));
}

void led_init(void)
{
    static const gpio_drv_config_t config =
    {
        .mode          = GPIO_DRV_MODE_OUTPUT,
        .otype         = GPIO_DRV_OTYPE_PUSH_PULL,
        .speed         = GPIO_DRV_SPEED_LOW,
        .pull          = GPIO_DRV_PULL_NONE,
        .alternate     = 0u,
        .initial_level = false
    };

    gpio_drv_init(LED_GPIO_PORT, LED_ALL_MASK, &config);
    led_all_off();
}

void led_set(led_t led, bool on)
{
    if (led >= LED_COUNT)
    {
        return;
    }

    if (on && led == LED_RED)
    {
        led_state[LED_YELLOW] = false;
    }
    else if (on && led == LED_YELLOW)
    {
        led_state[LED_RED] = false;
    }

    led_state[led] = on;
    led_apply();
}

void led_toggle(led_t led)
{
    if (led < LED_COUNT)
    {
        led_set(led, !led_state[led]);
    }
}

bool led_is_on(led_t led)
{
    return (led < LED_COUNT) ? led_state[led] : false;
}

void led_all_off(void)
{
    for (led_t i = 0; i < LED_COUNT; i++)
    {
        led_state[i] = false;
    }
    led_apply();
}
