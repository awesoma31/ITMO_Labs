#include "gpio_drv.h"

#include <stddef.h>

#define GPIO_DRV_PORT_STRIDE 0x400u
#define GPIO_DRV_FIELD2_MASK 0x3u
#define GPIO_DRV_FIELD4_MASK 0xFu

static uint32_t gpio_drv_port_index(const GPIO_TypeDef *port)
{
    return ((uint32_t)(uintptr_t)port - (uint32_t)GPIOA_BASE) / GPIO_DRV_PORT_STRIDE;
}

static void gpio_drv_write_field2(volatile uint32_t *reg, uint8_t pin, uint32_t value)
{
    uint32_t shift = (uint32_t)pin * 2u;
    uint32_t tmp   = *reg;

    tmp &= ~(GPIO_DRV_FIELD2_MASK << shift);
    tmp |= (value & GPIO_DRV_FIELD2_MASK) << shift;
    *reg = tmp;
}

static uint32_t gpio_drv_read_field2(const volatile uint32_t *reg, uint8_t pin)
{
    return (*reg >> ((uint32_t)pin * 2u)) & GPIO_DRV_FIELD2_MASK;
}

static void gpio_drv_write_alternate(GPIO_TypeDef *port, uint8_t pin, uint8_t alternate)
{
    volatile uint32_t *reg = &port->AFR[pin >> 3u];
    uint32_t shift = (uint32_t)(pin & 0x7u) * 4u;
    uint32_t tmp   = *reg;

    tmp &= ~(GPIO_DRV_FIELD4_MASK << shift);
    tmp |= ((uint32_t)alternate & GPIO_DRV_FIELD4_MASK) << shift;
    *reg = tmp;
}

void gpio_drv_clock_enable(const GPIO_TypeDef *port)
{
    uint32_t bit = 1u << gpio_drv_port_index(port);

    RCC->AHB1ENR |= bit;
    (void)RCC->AHB1ENR;
}

void gpio_drv_init(GPIO_TypeDef *port, uint16_t pin_mask, const gpio_drv_config_t *config)
{
    if (port == NULL || config == NULL)
    {
        return;
    }

    gpio_drv_clock_enable(port);

    for (uint8_t pin = 0u; pin < GPIO_DRV_PIN_COUNT; pin++)
    {
        if ((pin_mask & (uint16_t)(1u << pin)) == 0u)
        {
            continue;
        }

        if (config->mode == GPIO_DRV_MODE_OUTPUT)
        {
            gpio_drv_write_pin(port, pin, config->initial_level);
        }

        if (config->otype == GPIO_DRV_OTYPE_OPEN_DRAIN)
        {
            port->OTYPER |= (uint32_t)(1u << pin);
        }
        else
        {
            port->OTYPER &= ~(uint32_t)(1u << pin);
        }

        gpio_drv_write_field2(&port->OSPEEDR, pin, (uint32_t)config->speed);
        gpio_drv_write_field2(&port->PUPDR, pin, (uint32_t)config->pull);

        if (config->mode == GPIO_DRV_MODE_ALTERNATE)
        {
            gpio_drv_write_alternate(port, pin, config->alternate);
        }

        gpio_drv_write_field2(&port->MODER, pin, (uint32_t)config->mode);
    }
}

void gpio_drv_get_config(const GPIO_TypeDef *port, uint8_t pin, gpio_drv_config_t *config)
{
    if (port == NULL || config == NULL || pin >= GPIO_DRV_PIN_COUNT)
    {
        return;
    }

    config->mode  = (gpio_drv_mode_t)gpio_drv_read_field2(&port->MODER, pin);
    config->speed = (gpio_drv_speed_t)gpio_drv_read_field2(&port->OSPEEDR, pin);
    config->pull  = (gpio_drv_pull_t)gpio_drv_read_field2(&port->PUPDR, pin);

    config->otype = ((port->OTYPER >> pin) & 1u) != 0u
                        ? GPIO_DRV_OTYPE_OPEN_DRAIN
                        : GPIO_DRV_OTYPE_PUSH_PULL;

    config->alternate = (uint8_t)((port->AFR[pin >> 3u] >> ((uint32_t)(pin & 0x7u) * 4u))
                                  & GPIO_DRV_FIELD4_MASK);

    config->initial_level = ((port->ODR >> pin) & 1u) != 0u;
}

bool gpio_drv_read_pin(const GPIO_TypeDef *port, uint8_t pin)
{
    return ((port->IDR >> pin) & 1u) != 0u;
}

uint16_t gpio_drv_read_port(const GPIO_TypeDef *port)
{
    return (uint16_t)port->IDR;
}

void gpio_drv_write_pin(GPIO_TypeDef *port, uint8_t pin, bool level)
{
    port->BSRR = level ? (uint32_t)(1u << pin)
                       : (uint32_t)(1u << (pin + GPIO_DRV_PIN_COUNT));
}

void gpio_drv_write_masked(GPIO_TypeDef *port, uint16_t set_mask, uint16_t reset_mask)
{
    port->BSRR = (uint32_t)set_mask | ((uint32_t)reset_mask << GPIO_DRV_PIN_COUNT);
}

void gpio_drv_toggle_pin(GPIO_TypeDef *port, uint8_t pin)
{
    uint32_t mask = 1u << pin;

    port->BSRR = ((port->ODR & mask) != 0u) ? (mask << GPIO_DRV_PIN_COUNT) : mask;
}
