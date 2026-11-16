#include "oled_drv.h"
#include "i2c_bus.h"
#include "pca9538.h"
#include "main.h"

#include <string.h>

#define OLED_I2C_ADDR        0x78u
#define OLED_CTRL_COMMAND    0x00u
#define OLED_CTRL_DATA       0x40u

#define OLED_RESET_EXPANDER  PCA9538_ADDR_SIGNALS
#define OLED_RESET_PIN_MASK  0x01u
#define OLED_RESET_PAUSE_MS  2u

static const uint8_t init_commands[] =
{
    0xAE,
    0x20, 0x00,
    0xC8,
    0x40,
    0x81, 0xFF,
    0xA1,
    0xA6,
    0xA8, 0x3F,
    0xA4,
    0xD3, 0x00,
    0xD5, 0xF0,
    0xD9, 0x22,
    0xDA, 0x12,
    0xDB, 0x20,
    0x8D, 0x14,
    0xAF
};

static const uint8_t window_commands[] =
{
    0x21, 0x00, OLED_WIDTH - 1u,
    0x22, 0x00, OLED_PAGES - 1u
};

static uint8_t front_buffer[OLED_BUFFER_SIZE];
static bool    ready;
static bool    busy;
static uint8_t next_page;

static bool oled_send_commands(const uint8_t *cmds, uint16_t len)
{
    return i2c_bus_reg_write(OLED_I2C_ADDR, OLED_CTRL_COMMAND, cmds, len);
}

static bool oled_hardware_reset(void)
{
    bool ok = pca9538_set_pins(OLED_RESET_EXPANDER, OLED_RESET_PIN_MASK, true)
           && pca9538_make_outputs(OLED_RESET_EXPANDER, OLED_RESET_PIN_MASK)
           && pca9538_set_pins(OLED_RESET_EXPANDER, OLED_RESET_PIN_MASK, false)
           && pca9538_set_pins(OLED_RESET_EXPANDER, OLED_RESET_PIN_MASK, true);

    HAL_Delay(OLED_RESET_PAUSE_MS);
    return ok;
}

bool oled_init(void)
{
    busy  = false;
    ready = oled_hardware_reset()
         && oled_send_commands(init_commands, (uint16_t)sizeof(init_commands));

    if (ready)
    {
        memset(front_buffer, 0, sizeof(front_buffer));
        busy      = true;
        next_page = 0u;
    }

    return ready;
}

bool oled_is_ready(void)
{
    return ready;
}

bool oled_is_busy(void)
{
    return busy;
}

bool oled_present(const uint8_t frame[OLED_BUFFER_SIZE])
{
    if (!ready || busy || frame == NULL)
    {
        return false;
    }

    memcpy(front_buffer, frame, OLED_BUFFER_SIZE);
    next_page = 0u;
    busy      = true;
    return true;
}

void oled_task(void)
{
    bool ok;

    if (!busy)
    {
        return;
    }

    ok = true;

    if (next_page == 0u)
    {
        ok = oled_send_commands(window_commands, (uint16_t)sizeof(window_commands));
    }

    ok = ok && i2c_bus_reg_write(OLED_I2C_ADDR, OLED_CTRL_DATA,
                                 &front_buffer[(uint32_t)next_page * OLED_WIDTH], OLED_WIDTH);

    if (!ok)
    {
        busy  = false;
        ready = false;
        return;
    }

    next_page++;

    if (next_page >= OLED_PAGES)
    {
        busy = false;
    }
}
