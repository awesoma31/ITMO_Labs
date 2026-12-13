#include "traffic_light.h"
#include "led_drv.h"
#include "button_drv.h"
#include "main.h"

#include <stdbool.h>
#include <stdint.h>

#define TL_GREEN_MS         2000u
#define TL_TIMEOUT_DEFAULT_S 8u
#define TL_GREEN_BLINK_MS   2000u
#define TL_YELLOW_MS        1000u
#define TL_BLINK_HALF_MS    250u

typedef enum
{
    TL_RED = 0,
    TL_GREEN,
    TL_GREEN_BLINK,
    TL_YELLOW
} tl_phase_t;

static tl_phase_t phase;
static uint32_t   phase_start;
static uint32_t   phase_duration;
static uint32_t   blink_tick;
static bool       request_green;
static tl_mode_t  mode;
static uint32_t   timeout_s;

static uint32_t tl_red_ms(void)
{
    return timeout_s * 1000u;
}

static uint32_t tl_red_short_ms(void)
{
    return tl_red_ms() / 4u;
}

static tl_phase_t tl_next_phase(tl_phase_t current)
{
    switch (current)
    {
    case TL_RED:         return TL_GREEN;
    case TL_GREEN:       return TL_GREEN_BLINK;
    case TL_GREEN_BLINK: return TL_YELLOW;
    default:             return TL_RED;
    }
}

static void tl_enter(tl_phase_t next, uint32_t now)
{
    phase       = next;
    phase_start = now;
    led_all_off();

    switch (next)
    {
    case TL_RED:
        led_set(LED_RED, true);
        phase_duration = request_green ? tl_red_short_ms() : tl_red_ms();
        request_green  = false;
        break;

    case TL_GREEN:
        led_set(LED_GREEN, true);
        phase_duration = TL_GREEN_MS;
        break;

    case TL_GREEN_BLINK:
        led_set(LED_GREEN, true);
        blink_tick     = now;
        phase_duration = TL_GREEN_BLINK_MS;
        break;

    case TL_YELLOW:
        led_set(LED_YELLOW, true);
        phase_duration = TL_YELLOW_MS;
        break;
    }
}

static void tl_on_press(uint32_t now)
{
    if (mode == TL_MODE_BUTTON_IGNORED)
    {
        return;
    }

    switch (phase)
    {
    case TL_RED:
        if ((uint32_t)(now - phase_start) >= tl_red_short_ms())
        {
            tl_enter(TL_GREEN, now);
        }
        else
        {
            phase_duration = tl_red_short_ms();
        }
        request_green = false;
        break;

    case TL_GREEN_BLINK:
    case TL_YELLOW:
        request_green = true;
        break;

    case TL_GREEN:
        break;
    }
}

void traffic_light_init(void)
{
    request_green = false;
    mode          = TL_MODE_BUTTON_ENABLED;
    timeout_s     = TL_TIMEOUT_DEFAULT_S;
    tl_enter(TL_RED, HAL_GetTick());
}

void traffic_light_task(void)
{
    uint32_t    now = HAL_GetTick();
    btn_event_t event;

    while ((event = button_get_event()) != BTN_EVENT_NONE)
    {
        if (event == BTN_EVENT_PRESSED)
        {
            tl_on_press(now);
        }
    }

    if (phase == TL_GREEN_BLINK)
    {
        if ((uint32_t)(now - blink_tick) >= TL_BLINK_HALF_MS)
        {
            blink_tick += TL_BLINK_HALF_MS;
            led_toggle(LED_GREEN);
        }
    }

    if ((uint32_t)(now - phase_start) >= phase_duration)
    {
        tl_enter(tl_next_phase(phase), now);
    }
}

void traffic_light_set_mode(tl_mode_t new_mode)
{
    if (new_mode == TL_MODE_BUTTON_ENABLED || new_mode == TL_MODE_BUTTON_IGNORED)
    {
        mode = new_mode;
    }
}

tl_mode_t traffic_light_get_mode(void)
{
    return mode;
}

bool traffic_light_set_timeout(uint32_t seconds)
{
    if (seconds < TL_TIMEOUT_MIN_S || seconds > TL_TIMEOUT_MAX_S)
    {
        return false;
    }

    timeout_s = seconds;

    if (phase == TL_RED)
    {
        phase_duration = tl_red_ms();
    }

    return true;
}

uint32_t traffic_light_get_timeout(void)
{
    return timeout_s;
}

const char *traffic_light_phase_name(void)
{
    switch (phase)
    {
    case TL_RED:         return "red";
    case TL_GREEN:       return "green";
    case TL_GREEN_BLINK: return "blinking green";
    default:             return "yellow";
    }
}
