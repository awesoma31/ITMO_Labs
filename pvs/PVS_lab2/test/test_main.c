#include "main.h"
#include "ring_buf.h"
#include "console.h"
#include "traffic_light.h"
#include "led_drv.h"

#include <stdio.h>
#include <string.h>

void fake_feed(const char *s);
void fake_press(void);
const char *fake_out(void);
void fake_out_clear(void);

static int failures;

static void check(const char *name, int ok)
{
    printf("  %-52s %s\n", name, ok ? "ok" : "ПРОВАЛ");
    if (!ok) failures++;
}

static void check_str(const char *name, const char *got, const char *want)
{
    int ok = (strstr(got, want) != NULL);
    printf("  %-52s %s\n", name, ok ? "ok" : "ПРОВАЛ");
    if (!ok) { printf("      ожидалось: «%s»\n      получено:  «%s»\n", want, got); failures++; }
}

static void test_ring_buf(void)
{
    ring_buf_t b;
    uint8_t v;
    unsigned i;

    puts("\nОчередь");
    ring_buf_clear(&b);
    check("пустая после очистки", ring_buf_is_empty(&b) && ring_buf_count(&b) == 0);
    check("чтение из пустой не удаётся", !ring_buf_get(&b, &v));

    for (i = 0; i < RING_BUF_SIZE; i++) ring_buf_put(&b, (uint8_t)i);
    check("заполняется до RING_BUF_SIZE", ring_buf_is_full(&b) && ring_buf_count(&b) == RING_BUF_SIZE);
    check("запись в полную отвергается", !ring_buf_put(&b, 0xFF));

    int order_ok = 1;
    for (i = 0; i < RING_BUF_SIZE; i++) { ring_buf_get(&b, &v); if (v != (uint8_t)i) order_ok = 0; }
    check("порядок FIFO сохранён", order_ok);
    check("после вычитывания пуста", ring_buf_is_empty(&b));

    for (i = 0; i < RING_BUF_SIZE * 3; i++) { ring_buf_put(&b, (uint8_t)i); ring_buf_get(&b, &v); }
    check("перенос через границу массива", v == (uint8_t)(RING_BUF_SIZE * 3 - 1) && ring_buf_is_empty(&b));
}

static void console_line(const char *cmd)
{
    fake_out_clear();
    fake_feed(cmd);
    fake_feed("\r");
    console_task();
}

static void test_console(void)
{
    puts("\nКоманды консоли");
    fake_set_tick(0);
    traffic_light_init();
    console_init();

    console_line("?");
    check_str("? сообщает фазу, режим, тайм-аут и P", fake_out(), "red, mode 1, timeout 8, P");

    console_line("set timeout 4");
    check_str("set timeout 4 принимается", fake_out(), "OK");
    check("тайм-аут применился", traffic_light_get_timeout() == 4);

    console_line("set timeout 0");
    check_str("нулевой тайм-аут отвергается", fake_out(), "error");
    check("прежнее значение сохранилось", traffic_light_get_timeout() == 4);

    console_line("set mode 2");
    check_str("set mode 2 принимается", fake_out(), "OK");
    check("режим применился", traffic_light_get_mode() == TL_MODE_BUTTON_IGNORED);

    console_line("set interrupts on");
    console_line("?");
    check_str("после включения прерываний в ответе I", fake_out(), ", I");

    console_line("abrakadabra");
    check_str("неизвестная команда отвергается", fake_out(), "error: unknown command");

    fake_out_clear();
    fake_feed("abc");
    console_task();
    check_str("символы отражаются эхом", fake_out(), "abc");

    fake_out_clear();
    fake_feed("\x7f\r");
    console_task();
    check_str("забой стирает символ", fake_out(), "\b \b");
}

static const char *phase_after(uint32_t ms)
{
    uint32_t i;
    for (i = 0; i < ms; i += 10) { fake_advance(10); traffic_light_task(); }
    return traffic_light_phase_name();
}

static void test_traffic_light(void)
{
    puts("\nАвтомат светофора");
    fake_set_tick(0);
    traffic_light_init();

    check("стартует с красного", strcmp(traffic_light_phase_name(), "red") == 0);
    check_str("красный держится 8 с", phase_after(7500), "red");
    check_str("через 8 с зелёный", phase_after(1000), "green");
    check_str("через 2 с зелёный мигающий", phase_after(2000), "blinking green");
    check_str("через 2 с жёлтый", phase_after(2000), "yellow");
    check_str("через 1 с снова красный", phase_after(1100), "red");

    puts("\nРеакция на кнопку");
    fake_set_tick(0);
    traffic_light_init();
    phase_after(3000);
    fake_press();
    traffic_light_task();
    check_str("красный горит дольше четверти — сразу зелёный", traffic_light_phase_name(), "green");

    fake_set_tick(0);
    traffic_light_init();
    phase_after(500);
    fake_press();
    traffic_light_task();
    check_str("нажатие в начале красного не переключает сразу", traffic_light_phase_name(), "red");
    check_str("но красный сокращается до 2 с", phase_after(1700), "green");

    puts("\nРежим 2: кнопка игнорируется");
    fake_set_tick(0);
    traffic_light_init();
    traffic_light_set_mode(TL_MODE_BUTTON_IGNORED);
    phase_after(3000);
    fake_press();
    traffic_light_task();
    check_str("нажатие не действует", traffic_light_phase_name(), "red");
    check_str("красный горит полные 8 с", phase_after(4500), "red");
    check_str("и только потом зелёный", phase_after(1000), "green");
}

int main(void)
{
    test_ring_buf();
    test_console();
    test_traffic_light();
    printf("\n%s\n", failures ? "ЕСТЬ ПРОВАЛЫ" : "Все проверки пройдены");
    printf("провалов: %d\n", failures);
    return failures ? 1 : 0;
}
