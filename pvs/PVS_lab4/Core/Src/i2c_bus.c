#include "i2c_bus.h"
#include "gpio_drv.h"
#include "main.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

#include <stddef.h>

#ifndef I2C_BUS_USE_IT
#define I2C_BUS_USE_IT 1
#endif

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
#define I2C_BUS_IRQ_PRIO          5u

typedef enum
{
    I2C_BUS_OP_WRITE = 0,
    I2C_BUS_OP_REG_WRITE,
    I2C_BUS_OP_REG_READ
} i2c_bus_op_t;

static I2C_HandleTypeDef hi2c;
static uint32_t          error_count;

static StaticSemaphore_t bus_mutex_storage;
static StaticSemaphore_t done_sem_storage;
static SemaphoreHandle_t bus_mutex;
static SemaphoreHandle_t done_sem;
static volatile bool     xfer_failed;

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

    HAL_NVIC_SetPriority(I2C1_EV_IRQn, I2C_BUS_IRQ_PRIO, 0u);
    HAL_NVIC_SetPriority(I2C1_ER_IRQn, I2C_BUS_IRQ_PRIO, 0u);
    HAL_NVIC_EnableIRQ(I2C1_EV_IRQn);
    HAL_NVIC_EnableIRQ(I2C1_ER_IRQn);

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

static bool i2c_bus_rtos_running(void)
{
    return xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
}

void I2C1_EV_IRQHandler(void)
{
    HAL_I2C_EV_IRQHandler(&hi2c);
}

void I2C1_ER_IRQHandler(void)
{
    HAL_I2C_ER_IRQHandler(&hi2c);
}

static void i2c_bus_finish_from_isr(bool failed)
{
    BaseType_t woken = pdFALSE;

    xfer_failed = failed;
    (void)xSemaphoreGiveFromISR(done_sem, &woken);
    portYIELD_FROM_ISR(woken);
}

void HAL_I2C_MasterTxCpltCallback(I2C_HandleTypeDef *handle)
{
    (void)handle;
    i2c_bus_finish_from_isr(false);
}

void HAL_I2C_MemTxCpltCallback(I2C_HandleTypeDef *handle)
{
    (void)handle;
    i2c_bus_finish_from_isr(false);
}

void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *handle)
{
    (void)handle;
    i2c_bus_finish_from_isr(false);
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *handle)
{
    (void)handle;
    i2c_bus_finish_from_isr(true);
}

static HAL_StatusTypeDef i2c_bus_start(i2c_bus_op_t op, uint8_t dev_addr, uint8_t reg,
                                       uint8_t *data, uint16_t len, bool use_it)
{
    uint32_t timeout = i2c_bus_timeout(len);

    switch (op)
    {
    case I2C_BUS_OP_WRITE:
        return use_it ? HAL_I2C_Master_Transmit_IT(&hi2c, dev_addr, data, len)
                      : HAL_I2C_Master_Transmit(&hi2c, dev_addr, data, len, timeout);

    case I2C_BUS_OP_REG_WRITE:
        return use_it ? HAL_I2C_Mem_Write_IT(&hi2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT, data, len)
                      : HAL_I2C_Mem_Write(&hi2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT, data, len, timeout);

    default:
        return use_it ? HAL_I2C_Mem_Read_IT(&hi2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT, data, len)
                      : HAL_I2C_Mem_Read(&hi2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT, data, len, timeout);
    }
}

static bool i2c_bus_transfer(i2c_bus_op_t op, uint8_t dev_addr, uint8_t reg,
                             uint8_t *data, uint16_t len)
{
    HAL_StatusTypeDef status;
    bool              use_it = (I2C_BUS_USE_IT != 0) && i2c_bus_rtos_running();
    bool              ok;

    if (data == NULL || len == 0u)
    {
        return false;
    }

    i2c_bus_lock();

    if (use_it)
    {
        (void)xSemaphoreTake(done_sem, 0u);
        xfer_failed = false;
        status      = i2c_bus_start(op, dev_addr, reg, data, len, true);

        if (status == HAL_OK)
        {
            if (xSemaphoreTake(done_sem, pdMS_TO_TICKS(i2c_bus_timeout(len)) + 1u) != pdTRUE)
            {
                status = HAL_TIMEOUT;
            }
            else if (xfer_failed)
            {
                status = HAL_ERROR;
            }
            else
            {
                status = HAL_OK;
            }
        }
    }
    else
    {
        status = i2c_bus_start(op, dev_addr, reg, data, len, false);
    }

    ok = i2c_bus_check(status);
    i2c_bus_unlock();
    return ok;
}

bool i2c_bus_init(void)
{
    error_count = 0u;
    hi2c.Instance = I2C_BUS_INSTANCE;

    if (bus_mutex == NULL)
    {
        bus_mutex = xSemaphoreCreateRecursiveMutexStatic(&bus_mutex_storage);
        done_sem  = xSemaphoreCreateBinaryStatic(&done_sem_storage);
    }

    return i2c_bus_restart();
}

void i2c_bus_lock(void)
{
    if (i2c_bus_rtos_running())
    {
        (void)xSemaphoreTakeRecursive(bus_mutex, portMAX_DELAY);
    }
}

void i2c_bus_unlock(void)
{
    if (i2c_bus_rtos_running())
    {
        (void)xSemaphoreGiveRecursive(bus_mutex);
    }
}

bool i2c_bus_write(uint8_t dev_addr, const uint8_t *data, uint16_t len)
{
    return i2c_bus_transfer(I2C_BUS_OP_WRITE, dev_addr, 0u, (uint8_t *)data, len);
}

bool i2c_bus_reg_write(uint8_t dev_addr, uint8_t reg, const uint8_t *data, uint16_t len)
{
    return i2c_bus_transfer(I2C_BUS_OP_REG_WRITE, dev_addr, reg, (uint8_t *)data, len);
}

bool i2c_bus_reg_read(uint8_t dev_addr, uint8_t reg, uint8_t *data, uint16_t len)
{
    return i2c_bus_transfer(I2C_BUS_OP_REG_READ, dev_addr, reg, data, len);
}

uint32_t i2c_bus_error_count(void)
{
    return error_count;
}
