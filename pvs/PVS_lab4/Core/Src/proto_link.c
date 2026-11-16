#include "proto_link.h"
#include "uart_drv.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

#include <string.h>

#define PROTO_CHECKSUM_MARK     '*'
#define PROTO_TAIL_LEN          5u
#define PROTO_TX_WAIT_STEP_MS   2u
#define PROTO_TX_WAIT_MAX_MS    100u

static proto_handler_t   command_handler;
static StaticSemaphore_t tx_mutex_storage;
static SemaphoreHandle_t tx_mutex;
static char            line[PROTO_LINE_MAX];
static size_t          line_len;
static bool            line_overflow;

static const char hex_digits[] = "0123456789ABCDEF";

static int hex_value(char ch)
{
    if (ch >= '0' && ch <= '9')
    {
        return ch - '0';
    }

    if (ch >= 'A' && ch <= 'F')
    {
        return ch - 'A' + 10;
    }

    if (ch >= 'a' && ch <= 'f')
    {
        return ch - 'a' + 10;
    }

    return -1;
}

uint8_t proto_checksum(const char *text, size_t len)
{
    uint8_t sum = 0u;

    for (size_t i = 0u; i < len; i++)
    {
        sum ^= (uint8_t)text[i];
    }

    return sum;
}

proto_frame_status_t proto_unframe(char *frame, char **body)
{
    char *mark;
    int   high;
    int   low;

    if (frame == NULL || body == NULL || frame[0] == '\0')
    {
        return PROTO_FRAME_EMPTY;
    }

    *body = frame;
    mark  = strrchr(frame, PROTO_CHECKSUM_MARK);

    if (mark == NULL)
    {
        return PROTO_FRAME_UNCHECKED;
    }

    high = hex_value(mark[1]);
    low  = (high >= 0) ? hex_value(mark[2]) : -1;

    if (low < 0 || mark[3] != '\0')
    {
        return PROTO_FRAME_BAD_CHECKSUM;
    }

    if (proto_checksum(frame, (size_t)(mark - frame)) != (uint8_t)((high << 4) | low))
    {
        return PROTO_FRAME_BAD_CHECKSUM;
    }

    *mark = '\0';
    return (frame[0] != '\0') ? PROTO_FRAME_OK : PROTO_FRAME_EMPTY;
}

static bool proto_rtos_running(void)
{
    return xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
}

static void proto_wait_tx_space(size_t needed)
{
    uint32_t waited = 0u;

    while (uart_tx_free() < needed && waited < PROTO_TX_WAIT_MAX_MS)
    {
        vTaskDelay(pdMS_TO_TICKS(PROTO_TX_WAIT_STEP_MS));
        waited += PROTO_TX_WAIT_STEP_MS;
    }
}

bool proto_send(const char *body)
{
    uint8_t sum;
    char    tail[6];
    size_t  len;
    bool    running;
    bool    done;

    if (body == NULL)
    {
        return false;
    }

    len     = strlen(body);
    running = proto_rtos_running();

    if (running)
    {
        (void)xSemaphoreTake(tx_mutex, portMAX_DELAY);
        proto_wait_tx_space(len + PROTO_TAIL_LEN);
    }

    sum     = proto_checksum(body, len);
    tail[0] = PROTO_CHECKSUM_MARK;
    tail[1] = hex_digits[sum >> 4];
    tail[2] = hex_digits[sum & 0x0Fu];
    tail[3] = '\r';
    tail[4] = '\n';
    tail[5] = '\0';

    done = uart_write_string(body) && uart_write_string(tail);

    if (running)
    {
        (void)xSemaphoreGive(tx_mutex);
    }

    return done;
}

static void proto_dispatch_line(void)
{
    char *body;

    line[line_len] = '\0';

    switch (proto_unframe(line, &body))
    {
    case PROTO_FRAME_OK:
    case PROTO_FRAME_UNCHECKED:
        if (command_handler != NULL)
        {
            command_handler(body);
        }
        break;

    case PROTO_FRAME_BAD_CHECKSUM:
        (void)proto_send("ERR CHECKSUM");
        break;

    default:
        break;
    }
}

static void proto_handle_byte(uint8_t byte)
{
    if (byte == '\r' || byte == '\n')
    {
        if (line_overflow)
        {
            (void)proto_send("ERR TOOLONG");
        }
        else if (line_len > 0u)
        {
            proto_dispatch_line();
        }

        line_len      = 0u;
        line_overflow = false;
        return;
    }

    if (byte < 0x20u || byte > 0x7Eu)
    {
        return;
    }

    if (line_len < (PROTO_LINE_MAX - 1u))
    {
        line[line_len++] = (char)byte;
    }
    else
    {
        line_overflow = true;
    }
}

void proto_init(proto_handler_t handler)
{
    if (tx_mutex == NULL)
    {
        tx_mutex = xSemaphoreCreateMutexStatic(&tx_mutex_storage);
    }

    command_handler = handler;
    line_len        = 0u;
    line_overflow   = false;
}

void proto_task(void)
{
    uint8_t byte;

    while (uart_read(&byte))
    {
        proto_handle_byte(byte);
    }
}
