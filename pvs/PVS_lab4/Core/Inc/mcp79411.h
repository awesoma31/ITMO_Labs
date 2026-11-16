#ifndef MCP79411_H
#define MCP79411_H

#include <stdbool.h>
#include <stdint.h>

#include "datetime.h"

typedef struct
{
    bool oscillator_enabled;
    bool oscillator_running;
    bool power_failed;
    bool battery_enabled;
} mcp79411_status_t;

bool mcp79411_read(datetime_t *dt, mcp79411_status_t *status);

bool mcp79411_write(const datetime_t *dt);

bool mcp79411_set_running(bool run);

#endif
