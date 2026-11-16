#include "clock_app.h"

#include "display_task.h"
#include "link_task.h"
#include "mcp79411.h"
#include "proto_link.h"
#include "led_drv.h"

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include <string.h>

#define CLOCK_TICK_MS          50u
#define CLOCK_OSC_FAIL_TICKS   (2000u / CLOCK_TICK_MS)
#define CLOCK_CMD_QUEUE_LEN    8u
#define CLOCK_CMD_POST_WAIT_MS 100u

#define CLOCK_TASK_PRIO        1u
#define DISPLAY_TASK_PRIO      2u
#define LINK_TASK_PRIO         3u
#define CLOCK_TASK_STACK       256u

static StaticTask_t  clock_tcb;
static StackType_t   clock_stack[CLOCK_TASK_STACK];

static StaticQueue_t snapshot_queue_storage;
static uint8_t       snapshot_queue_buf[sizeof(clock_snapshot_t)];
static QueueHandle_t snapshot_queue;

static StaticQueue_t cmd_queue_storage;
static uint8_t       cmd_queue_buf[CLOCK_CMD_QUEUE_LEN * sizeof(clock_cmd_t)];
static QueueHandle_t cmd_queue;

static clock_snapshot_t current;
static bool             have_snapshot;
static uint32_t         osc_bad_ticks;

static const char *const state_tokens[] = { "RUN", "STOP", "ERR" };
static const char *const state_titles[] = { "RUNNING", "STOPPED", "ERROR" };
static const char *const fault_tokens[] = { "", "I2C", "OSC", "DATA" };

const char *clock_state_token(clock_state_t state)
{
    return state_tokens[state];
}

const char *clock_state_title(clock_state_t state)
{
    return state_titles[state];
}

const char *clock_fault_token(clock_fault_t fault)
{
    return fault_tokens[fault];
}

void clock_msg_append(char *buf, size_t *len, const char *text)
{
    size_t n = strlen(text);

    if (*len + n >= CLOCK_MSG_MAX)
    {
        n = CLOCK_MSG_MAX - 1u - *len;
    }

    memcpy(&buf[*len], text, n);
    *len += n;
    buf[*len] = '\0';
}

static void send_time_report(void)
{
    char   msg[CLOCK_MSG_MAX];
    char   time_text[DATETIME_TIME_LEN + 1u];
    char   date_text[DATETIME_DATE_LEN + 1u];
    char   weekday[2];
    size_t len = 0u;

    if (current.time_valid)
    {
        datetime_format_time(&current.time, time_text);
        datetime_format_date(&current.time, date_text);
    }
    else
    {
        strcpy(time_text, "--:--:--");
        strcpy(date_text, "--/--/--");
    }

    weekday[0] = current.time_valid ? (char)('0' + current.time.weekday) : '0';
    weekday[1] = '\0';

    msg[0] = '\0';
    clock_msg_append(msg, &len, "TIME ");
    clock_msg_append(msg, &len, time_text);
    clock_msg_append(msg, &len, " ");
    clock_msg_append(msg, &len, date_text);
    clock_msg_append(msg, &len, " ");
    clock_msg_append(msg, &len, weekday);
    clock_msg_append(msg, &len, " ");
    clock_msg_append(msg, &len, state_tokens[current.state]);

    if (current.state == CLOCK_STATE_ERROR)
    {
        clock_msg_append(msg, &len, " ");
        clock_msg_append(msg, &len, fault_tokens[current.fault]);
    }

    (void)proto_send(msg);
}

static void send_reply(const char *status, const char *command, const char *detail)
{
    char   msg[CLOCK_MSG_MAX];
    size_t len = 0u;

    msg[0] = '\0';
    clock_msg_append(msg, &len, status);
    clock_msg_append(msg, &len, " ");
    clock_msg_append(msg, &len, command);

    if (detail != NULL)
    {
        clock_msg_append(msg, &len, " ");
        clock_msg_append(msg, &len, detail);
    }

    (void)proto_send(msg);
}

static clock_snapshot_t read_clock(void)
{
    clock_snapshot_t  snap;
    mcp79411_status_t status;

    memset(&snap, 0, sizeof(snap));

    if (!mcp79411_read(&snap.time, &status))
    {
        snap.state    = CLOCK_STATE_ERROR;
        snap.fault    = CLOCK_FAULT_I2C;
        osc_bad_ticks = 0u;
        return snap;
    }

    snap.time_valid = datetime_is_valid(&snap.time);

    if (status.oscillator_enabled && !status.oscillator_running)
    {
        osc_bad_ticks++;
    }
    else
    {
        osc_bad_ticks = 0u;
    }

    if (!snap.time_valid)
    {
        snap.state = CLOCK_STATE_ERROR;
        snap.fault = CLOCK_FAULT_DATA;
    }
    else if (!status.oscillator_enabled)
    {
        snap.state = CLOCK_STATE_STOPPED;
    }
    else if (osc_bad_ticks >= CLOCK_OSC_FAIL_TICKS)
    {
        snap.state = CLOCK_STATE_ERROR;
        snap.fault = CLOCK_FAULT_OSC;
    }
    else
    {
        snap.state = CLOCK_STATE_RUNNING;
    }

    return snap;
}

static bool snapshot_changed(const clock_snapshot_t *a, const clock_snapshot_t *b)
{
    return a->state != b->state || a->fault != b->fault || a->time_valid != b->time_valid
        || (a->time_valid && !datetime_equal(&a->time, &b->time));
}

static void show_state_on_leds(clock_state_t state)
{
    led_all_off();
    led_set((state == CLOCK_STATE_RUNNING) ? LED_GREEN
            : (state == CLOCK_STATE_STOPPED) ? LED_YELLOW : LED_RED, true);
}

static void refresh_clock(void)
{
    clock_snapshot_t snap = read_clock();

    if (have_snapshot && !snapshot_changed(&snap, &current))
    {
        return;
    }

    if (!have_snapshot || snap.state != current.state)
    {
        show_state_on_leds(snap.state);
    }

    current       = snap;
    have_snapshot = true;
    (void)xQueueOverwrite(snapshot_queue, &current);
    send_time_report();
}

static void command_set(const datetime_t *dt)
{
    if (!mcp79411_write(dt))
    {
        send_reply("ERR", "SET", "I2C");
        return;
    }

    send_reply("OK", "SET", NULL);
    osc_bad_ticks = 0u;
    have_snapshot = false;
    refresh_clock();
}

static void command_run(const char *name, bool run)
{
    if (!mcp79411_set_running(run))
    {
        send_reply("ERR", name, "I2C");
        return;
    }

    send_reply("OK", name, NULL);
    osc_bad_ticks = 0u;
    refresh_clock();
}

static void execute_command(const clock_cmd_t *cmd)
{
    switch (cmd->type)
    {
    case CLOCK_CMD_GET:
        send_time_report();
        break;

    case CLOCK_CMD_SET:
        command_set(&cmd->time);
        break;

    case CLOCK_CMD_START:
        command_run("START", true);
        break;

    default:
        command_run("STOP", false);
        break;
    }
}

static void clock_task(void *arg)
{
    const TickType_t period    = pdMS_TO_TICKS(CLOCK_TICK_MS);
    TickType_t       last_poll = xTaskGetTickCount();
    clock_cmd_t      cmd;

    (void)arg;
    refresh_clock();

    for (;;)
    {
        TickType_t elapsed = xTaskGetTickCount() - last_poll;
        TickType_t wait    = (elapsed >= period) ? 0u : (period - elapsed);

        if (xQueueReceive(cmd_queue, &cmd, wait) == pdTRUE)
        {
            execute_command(&cmd);
            continue;
        }

        last_poll += period;

        if ((TickType_t)(xTaskGetTickCount() - last_poll) >= period)
        {
            last_poll = xTaskGetTickCount();
        }

        refresh_clock();
    }
}

bool clock_app_get_snapshot(clock_snapshot_t *snap, bool wait)
{
    return xQueuePeek(snapshot_queue, snap, wait ? portMAX_DELAY : 0u) == pdTRUE;
}

bool clock_app_post_command(const clock_cmd_t *cmd)
{
    return xQueueSend(cmd_queue, cmd, pdMS_TO_TICKS(CLOCK_CMD_POST_WAIT_MS)) == pdTRUE;
}

void clock_app_start(void)
{
    have_snapshot = false;
    osc_bad_ticks = 0u;

    snapshot_queue = xQueueCreateStatic(1u, sizeof(clock_snapshot_t),
                                        snapshot_queue_buf, &snapshot_queue_storage);
    cmd_queue      = xQueueCreateStatic(CLOCK_CMD_QUEUE_LEN, sizeof(clock_cmd_t),
                                        cmd_queue_buf, &cmd_queue_storage);

    (void)xTaskCreateStatic(clock_task, "clock", CLOCK_TASK_STACK, NULL,
                            CLOCK_TASK_PRIO, clock_stack, &clock_tcb);
    display_task_start(DISPLAY_TASK_PRIO);
    link_task_start(LINK_TASK_PRIO);
}
