#include "proto_link.h"
#include "uart_drv.h"

#include <string.h>

#define PROTO_CHECKSUM_MARK '*'

static proto_handler_t command_handler;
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

bool proto_send(const char *body)
{
    uint8_t sum;
    char    tail[6];

    if (body == NULL)
    {
        return false;
    }

    sum     = proto_checksum(body, strlen(body));
    tail[0] = PROTO_CHECKSUM_MARK;
    tail[1] = hex_digits[sum >> 4];
    tail[2] = hex_digits[sum & 0x0Fu];
    tail[3] = '\r';
    tail[4] = '\n';
    tail[5] = '\0';

    return uart_write_string(body) && uart_write_string(tail);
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
