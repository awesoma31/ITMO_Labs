#include "mcp79411.h"
#include "i2c_bus.h"
#include "main.h"

#include <stddef.h>

#define MCP79411_I2C_ADDR     0xDEu

#define MCP79411_REG_RTCSEC   0x00u
#define MCP79411_REG_RTCHOUR  0x02u
#define MCP79411_REG_RTCWKDAY 0x03u
#define MCP79411_REG_CONTROL  0x07u
#define MCP79411_TIME_REGS    7u

#define MCP79411_SEC_ST       0x80u
#define MCP79411_HOUR_12H     0x40u
#define MCP79411_HOUR_PM      0x20u
#define MCP79411_WKDAY_OSCRUN 0x20u
#define MCP79411_WKDAY_PWRFAIL 0x10u
#define MCP79411_WKDAY_VBATEN 0x08u
#define MCP79411_CTRL_EXTOSC  0x08u

#define MCP79411_STOP_TIMEOUT_MS 20u

enum
{
    IDX_SEC = 0, IDX_MIN, IDX_HOUR, IDX_WKDAY, IDX_DATE, IDX_MONTH, IDX_YEAR
};

static uint8_t bcd_to_bin(uint8_t bcd)
{
    uint8_t high = (uint8_t)(bcd >> 4);
    uint8_t low  = (uint8_t)(bcd & 0x0Fu);

    return (high > 9u || low > 9u) ? 0xFFu : (uint8_t)(high * 10u + low);
}

static uint8_t bin_to_bcd(uint8_t value)
{
    return (uint8_t)(((value / 10u) << 4) | (value % 10u));
}

static uint8_t decode_hour(uint8_t reg)
{
    uint8_t hour;

    if ((reg & MCP79411_HOUR_12H) == 0u)
    {
        return bcd_to_bin((uint8_t)(reg & 0x3Fu));
    }

    hour = bcd_to_bin((uint8_t)(reg & 0x1Fu));

    if (hour == 0xFFu || hour < 1u || hour > 12u)
    {
        return 0xFFu;
    }

    hour = (uint8_t)(hour % 12u);
    return ((reg & MCP79411_HOUR_PM) != 0u) ? (uint8_t)(hour + 12u) : hour;
}

static bool mcp79411_modify(uint8_t reg, uint8_t set_mask, uint8_t clear_mask)
{
    uint8_t value;

    if (!i2c_bus_reg_read(MCP79411_I2C_ADDR, reg, &value, 1u))
    {
        return false;
    }

    value = (uint8_t)((value | set_mask) & (uint8_t)~clear_mask);
    return i2c_bus_reg_write(MCP79411_I2C_ADDR, reg, &value, 1u);
}

static bool mcp79411_wait_stopped(void)
{
    uint32_t start = HAL_GetTick();
    uint8_t  wkday;

    do
    {
        if (!i2c_bus_reg_read(MCP79411_I2C_ADDR, MCP79411_REG_RTCWKDAY, &wkday, 1u))
        {
            return false;
        }

        if ((wkday & MCP79411_WKDAY_OSCRUN) == 0u)
        {
            return true;
        }
    } while ((uint32_t)(HAL_GetTick() - start) < MCP79411_STOP_TIMEOUT_MS);

    return false;
}

bool mcp79411_read(datetime_t *dt, mcp79411_status_t *status)
{
    uint8_t regs[MCP79411_TIME_REGS];

    if (dt == NULL || status == NULL)
    {
        return false;
    }

    if (!i2c_bus_reg_read(MCP79411_I2C_ADDR, MCP79411_REG_RTCSEC, regs, MCP79411_TIME_REGS))
    {
        return false;
    }

    dt->second  = bcd_to_bin((uint8_t)(regs[IDX_SEC] & 0x7Fu));
    dt->minute  = bcd_to_bin((uint8_t)(regs[IDX_MIN] & 0x7Fu));
    dt->hour    = decode_hour(regs[IDX_HOUR]);
    dt->weekday = (uint8_t)(regs[IDX_WKDAY] & 0x07u);
    dt->day     = bcd_to_bin((uint8_t)(regs[IDX_DATE] & 0x3Fu));
    dt->month   = bcd_to_bin((uint8_t)(regs[IDX_MONTH] & 0x1Fu));
    dt->year    = bcd_to_bin(regs[IDX_YEAR]);

    status->oscillator_enabled = (regs[IDX_SEC] & MCP79411_SEC_ST) != 0u;
    status->oscillator_running = (regs[IDX_WKDAY] & MCP79411_WKDAY_OSCRUN) != 0u;
    status->power_failed       = (regs[IDX_WKDAY] & MCP79411_WKDAY_PWRFAIL) != 0u;
    status->battery_enabled    = (regs[IDX_WKDAY] & MCP79411_WKDAY_VBATEN) != 0u;

    return true;
}

bool mcp79411_write(const datetime_t *dt)
{
    uint8_t stop = 0u;
    uint8_t regs[MCP79411_TIME_REGS];

    if (dt == NULL || !datetime_is_valid(dt))
    {
        return false;
    }

    regs[IDX_SEC]   = (uint8_t)(bin_to_bcd(dt->second) | MCP79411_SEC_ST);
    regs[IDX_MIN]   = bin_to_bcd(dt->minute);
    regs[IDX_HOUR]  = bin_to_bcd(dt->hour);
    regs[IDX_WKDAY] = (uint8_t)(dt->weekday | MCP79411_WKDAY_VBATEN);
    regs[IDX_DATE]  = bin_to_bcd(dt->day);
    regs[IDX_MONTH] = bin_to_bcd(dt->month);
    regs[IDX_YEAR]  = bin_to_bcd(dt->year);

    return i2c_bus_reg_write(MCP79411_I2C_ADDR, MCP79411_REG_RTCSEC, &stop, 1u)
        && mcp79411_wait_stopped()
        && mcp79411_modify(MCP79411_REG_CONTROL, 0u, MCP79411_CTRL_EXTOSC)
        && i2c_bus_reg_write(MCP79411_I2C_ADDR, MCP79411_REG_RTCSEC, regs, MCP79411_TIME_REGS);
}

bool mcp79411_set_running(bool run)
{
    if (!run)
    {
        return mcp79411_modify(MCP79411_REG_RTCSEC, 0u, MCP79411_SEC_ST);
    }

    return mcp79411_modify(MCP79411_REG_CONTROL, 0u, MCP79411_CTRL_EXTOSC)
        && mcp79411_modify(MCP79411_REG_RTCWKDAY, MCP79411_WKDAY_VBATEN, 0u)
        && mcp79411_modify(MCP79411_REG_RTCSEC, MCP79411_SEC_ST, 0u);
}
