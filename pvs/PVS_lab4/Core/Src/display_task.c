#include "display_task.h"

#include "clock_app.h"
#include "oled_drv.h"
#include "gfx.h"

#include "FreeRTOS.h"
#include "task.h"

#include <string.h>

#define DISPLAY_TASK_STACK        256u
#define DISPLAY_RETRY_PERIOD_MS   2000u
#define DISPLAY_COUNTER_MODULO    100u

volatile uint32_t display_fps;

static StaticTask_t display_tcb;
static StackType_t  display_stack[DISPLAY_TASK_STACK];
static gfx_canvas_t canvas;

static void render_frame(const clock_snapshot_t *snap, uint8_t counter)
{
    char   time_text[DATETIME_TIME_LEN + 1u];
    char   date_text[DATETIME_DATE_LEN + 1u];
    char   status[CLOCK_MSG_MAX];
    char   counter_text[3];
    size_t len = 0u;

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

    status[0] = '\0';
    clock_msg_append(status, &len, clock_state_title(snap->state));

    if (snap->state == CLOCK_STATE_ERROR)
    {
        clock_msg_append(status, &len, ": ");
        clock_msg_append(status, &len, clock_fault_token(snap->fault));
    }

    counter_text[0] = (char)('0' + counter / 10u);
    counter_text[1] = (char)('0' + counter % 10u);
    counter_text[2] = '\0';

    gfx_fill(&canvas, GFX_BLACK);
    gfx_draw_text_aligned(&canvas, 0, "MCP79411 CLOCK", 1u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 0, counter_text, 1u, GFX_ALIGN_RIGHT, GFX_WHITE);
    gfx_draw_hline(&canvas, 0, 9, (int16_t)OLED_WIDTH, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 13, time_text, 2u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 31, date_text, 2u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 46,
                          snap->time_valid ? datetime_weekday_name(snap->time.weekday) : "---",
                          1u, GFX_ALIGN_CENTER, GFX_WHITE);
    gfx_fill_rect(&canvas, 0, 55, (int16_t)OLED_WIDTH, 9, GFX_WHITE);
    gfx_draw_text_aligned(&canvas, 56, status, 1u, GFX_ALIGN_CENTER, GFX_BLACK);
}

static void flush_display(void)
{
    while (oled_is_busy())
    {
        oled_task();
    }
}

static void display_task(void *arg)
{
    const TickType_t period      = pdMS_TO_TICKS(DISPLAY_FRAME_PERIOD_MS);
    TickType_t       last_wake;
    TickType_t       last_retry;
    TickType_t       fps_window;
    uint32_t         fps_frames  = 0u;
    uint8_t          counter     = 0u;
    clock_snapshot_t snap;

    (void)arg;

    (void)oled_init();
    flush_display();
    (void)clock_app_get_snapshot(&snap, true);

    last_wake  = xTaskGetTickCount();
    last_retry = last_wake;
    fps_window = last_wake;

    for (;;)
    {
        vTaskDelayUntil(&last_wake, period);

        if ((TickType_t)(xTaskGetTickCount() - fps_window) >= pdMS_TO_TICKS(1000u))
        {
            fps_window += pdMS_TO_TICKS(1000u);
            display_fps = fps_frames;
            fps_frames  = 0u;
        }

        if (!oled_is_ready())
        {
            if ((TickType_t)(xTaskGetTickCount() - last_retry) >= pdMS_TO_TICKS(DISPLAY_RETRY_PERIOD_MS))
            {
                last_retry = xTaskGetTickCount();
                (void)oled_init();
                flush_display();
            }
            continue;
        }

        (void)clock_app_get_snapshot(&snap, false);
        render_frame(&snap, counter);

        if (oled_present(gfx_frame(&canvas)))
        {
            flush_display();

            if (oled_is_ready())
            {
                counter = (uint8_t)((counter + 1u) % DISPLAY_COUNTER_MODULO);
                fps_frames++;
            }
        }
    }
}

void display_task_start(uint32_t priority)
{
    display_fps = 0u;
    (void)xTaskCreateStatic(display_task, "display", DISPLAY_TASK_STACK, NULL,
                            (UBaseType_t)priority, display_stack, &display_tcb);
}
