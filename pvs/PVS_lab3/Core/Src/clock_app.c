#include "clock_app.h"

#include "datetime.h"
#include "mcp79411.h"
#include "oled_drv.h"
#include "gfx.h"
#include "proto_link.h"
#include "tick_timer.h"
#include "led_drv.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define CLOCK_TICK_MS             50u
#define CLOCK_OSC_FAIL_TICKS      (2000u / CLOCK_TICK_MS)
#define CLOCK_DISPLAY_RETRY_TICKS (2000u / CLOCK_TICK_MS)
#define CLOCK_MAX_TOKENS          5u
#define CLOCK_MSG_MAX             48u

typedef enum
{
    CLOCK_STATE_RUNNING = 0,
    CLOCK_STATE_STOPPED,
    CLOCK_STATE_ERROR
} clock_state_t;

typedef enum
{
    CLOCK_FAULT_NONE = 0,
    CLOCK_FAULT_I2C,
    CLOCK_FAULT_OSC,
    CLOCK_FAULT_DATA
} clock_fault_t;

typedef struct
{
    datetime_t    time;
    bool          time_valid;
    clock_state_t state;
    clock_fault_t fault;
} clock_snapshot_t;

static clock_snapshot_t current;
static bool             have_snapshot;
static uint32_t         osc_bad_ticks;
static uint32_t         display_retry_ticks;
static bool             display_dirty;
static gfx_canvas_t     canvas;

static const char *const state_tokens[] = { "RUN", "STOP", "ERR" };
static const char *const fault_tokens[] = { "", "I2C", "OSC", "DATA" };
static const char *const state_titles[] = { "RUNNING", "STOPPED", "ERROR" };

static void append(char *buf, size_t *len, const char *text)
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

static void format_snapshot_time(const clock_snapshot_t *snap, char *time_text, char *date_text)
{
    if (snap->time_valid)
    {
        datetime_format_time(&snap->time, time_text);
        datetime_format_date(&snap->time, date_text);
    }
    else
    {
        strcpy(time_text, "--:--:--");
        strcpy(date_text, "--/--/--");
    }
}

static void send_time_report(void)
{
    char   msg[CLOCK_MSG_MAX];
    char   time_text[DATETIME_TIME_LEN + 1u];
    char   date_text[DATETIME_DATE_LEN + 1u];
    char   weekday[2];
    size_t len = 0u;

    format_snapshot_time(&current, time_text, date_text);
    weekday[0] = current.time_valid ? (char)('0' + current.time.weekday) : '0';
    weekday[1] = '\0';

    msg[0] = '\0';
    append(msg, &len, "TIME ");
    append(msg, &len, time_text);
    append(msg, &len, " ");
    append(msg, &len, date_text);
    append(msg, &len, " ");
    append(msg, &len, weekday);
    append(msg, &len, " ");
    append(msg, &len, state_tokens[current.state]);

    if (current.state == CLOCK_STATE_ERROR)
    {
        append(msg, &len, " ");
        append(msg, &len, fault_tokens[current.fault]);
    }

    (void)proto_send(msg);
}

static void send_reply(const char *status, const char *command, const char *detail)
{
    char   msg[CLOCK_MSG_MAX];
    size_t len = 0u;

    msg[0] = '\0';
    append(msg, &len, status);
    append(msg, &len, " ");
    append(msg, &len, command);

    if (detail != NULL)
    {
        append(msg, &len, " ");
        append(msg, &len, detail);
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
        snap.state  = CLOCK_STATE_ERROR;
        snap.fault  = CLOCK_FAULT_I2C;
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
    display_dirty = true;
    send_time_report();
}

static void render_display(void)
{
    char time_text[DATETIME_TIME_LEN + 1u];
    char date_text[DATETIME_DATE_LEN + 1u];
    char status[CLOCK_MSG_MAX];
    size_t len = 0u;

    format_snapshot_time(&current, time_text, date_text);

    status[0] = '\0';
    append(status, &len, state_titles[current.state]);

    if (current.state == CLOCK_STATE_ERROR)
    {
        append(status, &len, ": ");
        append(status, &len, fault_tokens[current.fault]);
    }

    gfx_fill(&canvas, GFX_BLACK);
    gfx_draw_text_aligned(&canvas, 0, "MCP79411 CLOCK", 1u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_draw_hline(&canvas, 0, 9, (int16_t)OLED_WIDTH, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 13, time_text, 2u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 31, date_text, 2u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 46,
                          current.time_valid ? datetime_weekday_name(current.time.weekday) : "---",
                          1u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_fill_rect(&canvas, 0, 55, (int16_t)OLED_WIDTH, 9, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 56, status, 1u, GFX_ALIGN_CENTER, GFX_BLACK);
}

static void update_display(void)
{
    if (!oled_is_ready())
    {
        if (++display_retry_ticks >= CLOCK_DISPLAY_RETRY_TICKS)
        {
            display_retry_ticks = 0u;
            display_dirty = oled_init() || display_dirty;
        }
        return;
    }

    if (display_dirty && !oled_is_busy())
    {
        render_display();
        display_dirty = !oled_present(gfx_frame(&canvas));
    }
}

static size_t split_tokens(char *text, char *tokens[CLOCK_MAX_TOKENS])
{
    size_t count = 0u;

    while (*text != '\0' && count < CLOCK_MAX_TOKENS)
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

    return (*text == '\0') ? count : (CLOCK_MAX_TOKENS + 1u);
}

static void command_set(char *tokens[], size_t count)
{
    datetime_t dt;

    if (count != 4u || !datetime_parse(tokens[1], tokens[2], tokens[3], &dt))
    {
        send_reply("ERR", "SET", "FORMAT");
        return;
    }

    if (!mcp79411_write(&dt))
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

static void handle_command(char *body)
{
    char  *tokens[CLOCK_MAX_TOKENS];
    size_t count = split_tokens(body, tokens);

    if (count == 0u || count > CLOCK_MAX_TOKENS)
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
        send_time_report();
    }
    else if (strcmp(tokens[0], "SET") == 0)
    {
        command_set(tokens, count);
    }
    else if (strcmp(tokens[0], "START") == 0 && count == 1u)
    {
        command_run("START", true);
    }
    else if (strcmp(tokens[0], "STOP") == 0 && count == 1u)
    {
        command_run("STOP", false);
    }
    else
    {
        (void)proto_send("ERR UNKNOWN");
    }
}

void clock_app_init(void)
{
    have_snapshot       = false;
    osc_bad_ticks       = 0u;
    display_retry_ticks = 0u;
    display_dirty       = true;

    proto_init(handle_command);
    (void)oled_init();
    (void)proto_send("HELLO CLOCK 1");
    refresh_clock();

    tick_timer_init(CLOCK_TICK_MS);
}

void clock_app_task(void)
{
    proto_task();
    oled_task();

    if (tick_timer_take())
    {
        refresh_clock();
        update_display();
    }
}
