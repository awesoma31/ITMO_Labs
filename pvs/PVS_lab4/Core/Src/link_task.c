#include "link_task.h"

#include "clock_app.h"
#include "proto_link.h"
#include "uart_drv.h"

#include "FreeRTOS.h"
#include "task.h"

#include <string.h>

#define LINK_TASK_STACK   256u
#define LINK_MAX_TOKENS   5u

static StaticTask_t link_tcb;
static StackType_t  link_stack[LINK_TASK_STACK];
static TaskHandle_t link_handle;

static void link_rx_from_isr(void)
{
    BaseType_t woken = pdFALSE;

    vTaskNotifyGiveFromISR(link_handle, &woken);
    portYIELD_FROM_ISR(woken);
}

static size_t split_tokens(char *text, char *tokens[LINK_MAX_TOKENS])
{
    size_t count = 0u;

    while (*text != '\0' && count < LINK_MAX_TOKENS)
    {
        while (*text == ' ')
        {
            *text++ = '\0';
        }

        if (*text == '\0')
        {
            break;
        }

        tokens[count++] = text;

        while (*text != ' ' && *text != '\0')
        {
            text++;
        }
    }

    return (*text == '\0') ? count : (LINK_MAX_TOKENS + 1u);
}

static void post_command(clock_cmd_type_t type, const datetime_t *dt, const char *name)
{
    clock_cmd_t cmd;

    memset(&cmd, 0, sizeof(cmd));
    cmd.type = type;

    if (dt != NULL)
    {
        cmd.time = *dt;
    }

    if (!clock_app_post_command(&cmd))
    {
        char   msg[CLOCK_MSG_MAX];
        size_t len = 0u;

        msg[0] = '\0';
        clock_msg_append(msg, &len, "ERR ");
        clock_msg_append(msg, &len, name);
        clock_msg_append(msg, &len, " BUSY");
        (void)proto_send(msg);
    }
}

static void handle_command(char *body)
{
    char      *tokens[LINK_MAX_TOKENS];
    size_t     count = split_tokens(body, tokens);
    datetime_t dt;

    if (count == 0u || count > LINK_MAX_TOKENS)
    {
        (void)proto_send("ERR FORMAT");
        return;
    }

    if (strcmp(tokens[0], "PING") == 0 && count == 1u)
    {
        (void)proto_send("PONG CLOCK 1");
    }
    else if (strcmp(tokens[0], "GET") == 0 && count == 1u)
    {
        post_command(CLOCK_CMD_GET, NULL, "GET");
    }
    else if (strcmp(tokens[0], "SET") == 0)
    {
        if (count != 4u || !datetime_parse(tokens[1], tokens[2], tokens[3], &dt))
        {
            (void)proto_send("ERR SET FORMAT");
            return;
        }

        post_command(CLOCK_CMD_SET, &dt, "SET");
    }
    else if (strcmp(tokens[0], "START") == 0 && count == 1u)
    {
        post_command(CLOCK_CMD_START, NULL, "START");
    }
    else if (strcmp(tokens[0], "STOP") == 0 && count == 1u)
    {
        post_command(CLOCK_CMD_STOP, NULL, "STOP");
    }
    else
    {
        (void)proto_send("ERR UNKNOWN");
    }
}

static void link_task(void *arg)
{
    (void)arg;

    uart_set_rx_callback(link_rx_from_isr);
    (void)proto_send("HELLO CLOCK 1");

    for (;;)
    {
        proto_task();
        (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    }
}

void link_task_start(uint32_t priority)
{
    proto_init(handle_command);
    link_handle = xTaskCreateStatic(link_task, "link", LINK_TASK_STACK, NULL,
                                    (UBaseType_t)priority, link_stack, &link_tcb);
}
