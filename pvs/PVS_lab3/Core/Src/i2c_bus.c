#include "i2c_bus.h"
#include "gpio_drv.h"
#include "main.h"

#include <stddef.h>

#define I2C_BUS_INSTANCE     I2C1
#define I2C_BUS_GPIO_PORT    GPIOB
#define I2C_BUS_SCL_PIN      8u
#define I2C_BUS_SDA_PIN      9u
#define I2C_BUS_GPIO_MASK    ((uint16_t)((1u << I2C_BUS_SCL_PIN) | (1u << I2C_BUS_SDA_PIN)))
#define I2C_BUS_GPIO_AF      4u
#define I2C_BUS_CLOCK_HZ     400000u

#define I2C_BUS_TIMEOUT_BASE_MS   5u
#define I2C_BUS_BYTES_PER_MS      40u
#define I2C_BUS_RECOVERY_CLOCKS   9u
#define I2C_BUS_RECOVERY_HALF_US  5u

static I2C_HandleTypeDef hi2c;
static uint32_t          error_count;

static void i2c_bus_delay_us(uint32_t us)
{
    uint32_t cycles = (SystemCoreClock / 1000000u) * us / 4u;

    while (cycles-- > 0u)
    {
        __NOP();
    }
}

static void i2c_bus_configure_pins(gpio_drv_mode_t mode)
{
    const gpio_drv_config_t config =
    {
        .mode          = mode,
        .otype         = GPIO_DRV_OTYPE_OPEN_DRAIN,
        .speed         = GPIO_DRV_SPEED_HIGH,
        .pull          = GPIO_DRV_PULL_UP,
        .alternate     = I2C_BUS_GPIO_AF,
        .initial_level = true
    };

    gpio_drv_init(I2C_BUS_GPIO_PORT, I2C_BUS_GPIO_MASK, &config);
}

static void i2c_bus_recover_lines(void)
{
    i2c_bus_configure_pins(GPIO_DRV_MODE_OUTPUT);

    for (uint8_t i = 0u; i < I2C_BUS_RECOVERY_CLOCKS; i++)
    {
        if (gpio_drv_read_pin(I2C_BUS_GPIO_PORT, I2C_BUS_SDA_PIN))
        {
            break;
        }

        gpio_drv_write_pin(I2C_BUS_GPIO_PORT, I2C_BUS_SCL_PIN, false);
        i2c_bus_delay_us(I2C_BUS_RECOVERY_HALF_US);
        gpio_drv_write_pin(I2C_BUS_GPIO_PORT, I2C_BUS_SCL_PIN, true);
        i2c_bus_delay_us(I2C_BUS_RECOVERY_HALF_US);
    }

    gpio_drv_write_pin(I2C_BUS_GPIO_PORT, I2C_BUS_SDA_PIN, false);
    i2c_bus_delay_us(I2C_BUS_RECOVERY_HALF_US);
    gpio_drv_write_pin(I2C_BUS_GPIO_PORT, I2C_BUS_SCL_PIN, true);
    i2c_bus_delay_us(I2C_BUS_RECOVERY_HALF_US);
    gpio_drv_write_pin(I2C_BUS_GPIO_PORT, I2C_BUS_SDA_PIN, true);
    i2c_bus_delay_us(I2C_BUS_RECOVERY_HALF_US);
}

static bool i2c_bus_start_controller(void)
{
    __HAL_RCC_I2C1_CLK_ENABLE();
    __HAL_RCC_I2C1_FORCE_RESET();
    __HAL_RCC_I2C1_RELEASE_RESET();

    hi2c.Instance             = I2C_BUS_INSTANCE;
    hi2c.Init.ClockSpeed      = I2C_BUS_CLOCK_HZ;
    hi2c.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c.Init.OwnAddress1     = 0u;
    hi2c.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    hi2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c.Init.OwnAddress2     = 0u;
    hi2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;

    if (HAL_I2C_Init(&hi2c) != HAL_OK)
    {
        return false;
    }

    return (HAL_I2CEx_ConfigAnalogFilter(&hi2c, I2C_ANALOGFILTER_ENABLE) == HAL_OK)
        && (HAL_I2CEx_ConfigDigitalFilter(&hi2c, 0u) == HAL_OK);
}

static bool i2c_bus_restart(void)
{
    (void)HAL_I2C_DeInit(&hi2c);
    i2c_bus_recover_lines();
    i2c_bus_configure_pins(GPIO_DRV_MODE_ALTERNATE);
    return i2c_bus_start_controller();
}

static uint32_t i2c_bus_timeout(uint16_t len)
{
    return I2C_BUS_TIMEOUT_BASE_MS + (uint32_t)len / I2C_BUS_BYTES_PER_MS;
}

static bool i2c_bus_check(HAL_StatusTypeDef status)
{
    if (status == HAL_OK)
    {
        return true;
    }

    error_count++;
    (void)i2c_bus_restart();
    return false;
}

bool i2c_bus_init(void)
{
    error_count = 0u;
    hi2c.Instance = I2C_BUS_INSTANCE;
    return i2c_bus_restart();
}

bool i2c_bus_write(uint8_t dev_addr, const uint8_t *data, uint16_t len)
{
    if (data == NULL || len == 0u)
    {
        return false;
    }

    return i2c_bus_check(HAL_I2C_Master_Transmit(&hi2c, dev_addr, (uint8_t *)data, len,
                                                 i2c_bus_timeout(len)));
}

bool i2c_bus_reg_write(uint8_t dev_addr, uint8_t reg, const uint8_t *data, uint16_t len)
{
    if (data == NULL || len == 0u)
    {
        return false;
    }

    return i2c_bus_check(HAL_I2C_Mem_Write(&hi2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT,
                                           (uint8_t *)data, len, i2c_bus_timeout(len)));
}

bool i2c_bus_reg_read(uint8_t dev_addr, uint8_t reg, uint8_t *data, uint16_t len)
{
    if (data == NULL || len == 0u)
    {
        return false;
    }

    return i2c_bus_check(HAL_I2C_Mem_Read(&hi2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT,
                                          data, len, i2c_bus_timeout(len)));
}

uint32_t i2c_bus_error_count(void)
{
    return error_count;
}
