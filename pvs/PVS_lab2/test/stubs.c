#include "main.h"
#include "led_drv.h"
#include "button_drv.h"
#include "uart_drv.h"
#include <stdbool.h>
#include <string.h>

static uint32_t tick;
uint32_t HAL_GetTick(void) { return tick; }
void fake_set_tick(uint32_t t) { tick = t; }
void fake_advance(uint32_t ms) { tick += ms; }

static bool leds[LED_COUNT];
void led_init(void) { memset(leds, 0, sizeof(leds)); }
void led_set(led_t l, bool on)
{
    if (l >= LED_COUNT) return;
    if (on && l == LED_RED)    leds[LED_YELLOW] = false;
    if (on && l == LED_YELLOW) leds[LED_RED]    = false;
    leds[l] = on;
}
void led_toggle(led_t l) { if (l < LED_COUNT) led_set(l, !leds[l]); }
bool led_is_on(led_t l)  { return (l < LED_COUNT) ? leds[l] : false; }
void led_all_off(void)   { memset(leds, 0, sizeof(leds)); }

static btn_event_t pending[8];
static unsigned pend_head, pend_tail;
void button_init(void) { pend_head = pend_tail = 0; }
void button_task(void) { }
bool button_is_pressed(void) { return false; }
btn_event_t button_get_event(void)
{
    if (pend_head == pend_tail) return BTN_EVENT_NONE;
    return pending[pend_tail++ % 8];
}
void fake_press(void) { pending[pend_head++ % 8] = BTN_EVENT_PRESSED; }

static char out_buf[4096];
static unsigned out_len;
static uart_mode_t umode = UART_MODE_POLLING;
void uart_init(uart_mode_t m) { umode = m; out_len = 0; }
void uart_set_mode(uart_mode_t m) { umode = m; }
uart_mode_t uart_get_mode(void) { return umode; }
void uart_task(void) { }
static char in_buf[512];
static unsigned in_head, in_tail;
void fake_feed(const char *s) { while (*s) in_buf[in_head++ % 512] = *s++; }
bool uart_read(uint8_t *b)
{
    if (in_tail == in_head) return false;
    *b = (uint8_t)in_buf[in_tail++ % 512];
    return true;
}
bool uart_write(uint8_t b) { if (out_len < sizeof(out_buf) - 1) out_buf[out_len++] = (char)b; return true; }
bool uart_write_string(const char *s) { while (*s) uart_write((uint8_t)*s++); return true; }
const char *fake_out(void) { out_buf[out_len] = '\0'; return out_buf; }
void fake_out_clear(void) { out_len = 0; }
