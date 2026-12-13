#include "console.h"
#include "uart_drv.h"
#include "traffic_light.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define CONSOLE_ASCII_DEL  0x7F
#define CONSOLE_ASCII_BS   0x08
#define CONSOLE_ASCII_SPACE 0x20

static char   line[CONSOLE_LINE_MAX];
static size_t line_len;
static bool   skip_lf;

static void console_put_line(const char *text)
{
    (void)uart_write_string(text);
    (void)uart_write_string("\r\n");
}

static size_t console_utoa(uint32_t value, char *out)
{
    char   tmp[10];
    size_t n = 0u;
    size_t i;

    if (value == 0u)
    {
        out[0] = '0';
        out[1] = '\0';
        return 1u;
    }

    while (value > 0u && n < sizeof(tmp))
    {
        tmp[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    }

    for (i = 0u; i < n; i++)
    {
        out[i] = tmp[n - 1u - i];
    }

    out[n] = '\0';
    return n;
}

static bool console_parse_u32(const char *text, uint32_t *value)
{
    uint32_t result = 0u;
    size_t   digits = 0u;

    if (text == NULL || *text == '\0')
    {
        return false;
    }

    while (*text != '\0')
    {
        if (*text < '0' || *text > '9')
        {
            return false;
        }

        if (result > (UINT32_MAX - (uint32_t)(*text - '0')) / 10u)
        {
            return false;
        }

        result = result * 10u + (uint32_t)(*text - '0');
        digits++;
        text++;
    }

    *value = result;
    return digits > 0u;
}

static void console_report_state(void)
{
    char   out[64];
    size_t n = 0u;
    const char *phase = traffic_light_phase_name();

    n += (size_t)strlen(strcpy(&out[n], phase));
    n += (size_t)strlen(strcpy(&out[n], ", mode "));
    n += console_utoa((uint32_t)traffic_light_get_mode(), &out[n]);
    n += (size_t)strlen(strcpy(&out[n], ", timeout "));
    n += console_utoa(traffic_light_get_timeout(), &out[n]);
    n += (size_t)strlen(strcpy(&out[n], ", "));
    out[n++] = (uart_get_mode() == UART_MODE_INTERRUPT) ? 'I' : 'P';
    out[n]   = '\0';

    console_put_line(out);
}

static void console_execute(const char *cmd)
{
    uint32_t value;

    if (strcmp(cmd, "?") == 0)
    {
        console_report_state();
    }
    else if (strcmp(cmd, "set mode 1") == 0)
    {
        traffic_light_set_mode(TL_MODE_BUTTON_ENABLED);
        console_put_line("OK");
    }
    else if (strcmp(cmd, "set mode 2") == 0)
    {
        traffic_light_set_mode(TL_MODE_BUTTON_IGNORED);
        console_put_line("OK");
    }
    else if (strncmp(cmd, "set timeout ", 12) == 0)
    {
        if (console_parse_u32(&cmd[12], &value) && traffic_light_set_timeout(value))
        {
            console_put_line("OK");
        }
        else
        {
            console_put_line("error: timeout out of range");
        }
    }
    else if (strcmp(cmd, "set interrupts on") == 0)
    {
        uart_set_mode(UART_MODE_INTERRUPT);
        console_put_line("OK");
    }
    else if (strcmp(cmd, "set interrupts off") == 0)
    {
        uart_set_mode(UART_MODE_POLLING);
        console_put_line("OK");
    }
    else
    {
        console_put_line("error: unknown command");
    }
}

static void console_handle_char(uint8_t byte)
{
    if (byte == '\n' && skip_lf)
    {
        skip_lf = false;
        return;
    }

    skip_lf = false;

    if (byte == '\r' || byte == '\n')
    {
        skip_lf = (byte == '\r');
        (void)uart_write_string("\r\n");
        line[line_len] = '\0';

        if (line_len > 0u)
        {
            console_execute(line);
        }

        line_len = 0u;
        return;
    }

    if (byte == CONSOLE_ASCII_BS || byte == CONSOLE_ASCII_DEL)
    {
        if (line_len > 0u)
        {
            line_len--;
            (void)uart_write_string("\b \b");
        }
        return;
    }

    if (byte < CONSOLE_ASCII_SPACE || byte > CONSOLE_ASCII_DEL)
    {
        return;
    }

    if (line_len < (CONSOLE_LINE_MAX - 1u))
    {
        line[line_len++] = (char)byte;
        (void)uart_write(byte);
    }
}

void console_init(void)
{
    line_len = 0u;
    skip_lf  = false;
    console_put_line("SDK-1.1M traffic light ready");
}

void console_task(void)
{
    uint8_t byte;

    while (uart_read(&byte))
    {
        console_handle_char(byte);
    }
}
