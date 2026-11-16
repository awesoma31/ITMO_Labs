#ifndef CLOCK_APP_H
#define CLOCK_APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "datetime.h"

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

typedef enum
{
    CLOCK_CMD_GET = 0,
    CLOCK_CMD_SET,
    CLOCK_CMD_START,
    CLOCK_CMD_STOP
} clock_cmd_type_t;

typedef struct
{
    clock_cmd_type_t type;
    datetime_t       time;
} clock_cmd_t;

#define CLOCK_MSG_MAX 48u

void clock_app_start(void);

bool clock_app_get_snapshot(clock_snapshot_t *snap, bool wait);

bool clock_app_post_command(const clock_cmd_t *cmd);

const char *clock_state_token(clock_state_t state);
const char *clock_state_title(clock_state_t state);
const char *clock_fault_token(clock_fault_t fault);

void clock_msg_append(char *buf, size_t *len, const char *text);

#endif
