#include "button_drv.h"
#include "gpio_drv.h"
#include "main.h"

#define BUTTON_GPIO_PORT   GPIOC
#define BUTTON_PIN         15u
#define BUTTON_DEBOUNCE_MS 20u
#define BUTTON_QUEUE_SIZE  8u

static bool     stable_pressed;
static bool     raw_last;
static uint32_t raw_change_tick;

static btn_event_t event_queue[BUTTON_QUEUE_SIZE];
static uint8_t     queue_head;
static uint8_t     queue_tail;

static bool button_read_raw(void)
{
    return !gpio_drv_read_pin(BUTTON_GPIO_PORT, BUTTON_PIN);
}

static void button_queue_push(btn_event_t event)
{
    uint8_t next = (uint8_t)((queue_head + 1u) % BUTTON_QUEUE_SIZE);

    if (next != queue_tail)
    {
        event_queue[queue_head] = event;
        queue_head = next;
    }
}

void button_init(void)
{
    static const gpio_drv_config_t config =
    {
        .mode          = GPIO_DRV_MODE_INPUT,
        .otype         = GPIO_DRV_OTYPE_PUSH_PULL,
        .speed         = GPIO_DRV_SPEED_LOW,
        .pull          = GPIO_DRV_PULL_NONE,
        .alternate     = 0u,
        .initial_level = false
    };

    gpio_drv_init(BUTTON_GPIO_PORT, (uint16_t)(1u << BUTTON_PIN), &config);

    raw_last        = button_read_raw();
    stable_pressed  = raw_last;
    raw_change_tick = HAL_GetTick();
    queue_head      = 0u;
    queue_tail      = 0u;
}

void button_task(void)
{
    uint32_t now = HAL_GetTick();
    bool     raw = button_read_raw();

    if (raw != raw_last)
    {
        raw_last        = raw;
        raw_change_tick = now;
        return;
    }

    if (raw == stable_pressed)
    {
        return;
    }

    if ((uint32_t)(now - raw_change_tick) >= BUTTON_DEBOUNCE_MS)
    {
        stable_pressed = raw;
        button_queue_push(stable_pressed ? BTN_EVENT_PRESSED : BTN_EVENT_RELEASED);
    }
}

btn_event_t button_get_event(void)
{
    btn_event_t event = BTN_EVENT_NONE;

    if (queue_tail != queue_head)
    {
        event      = event_queue[queue_tail];
        queue_tail = (uint8_t)((queue_tail + 1u) % BUTTON_QUEUE_SIZE);
    }

    return event;
}

bool button_is_pressed(void)
{
    return stable_pressed;
}
