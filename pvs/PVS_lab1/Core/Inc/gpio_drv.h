#ifndef GPIO_DRV_H
#define GPIO_DRV_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f4xx.h"

#define GPIO_DRV_PIN_COUNT 16u

typedef enum
{
    GPIO_DRV_MODE_INPUT     = 0u,
    GPIO_DRV_MODE_OUTPUT    = 1u,
    GPIO_DRV_MODE_ALTERNATE = 2u,
    GPIO_DRV_MODE_ANALOG    = 3u
} gpio_drv_mode_t;

typedef enum
{
    GPIO_DRV_OTYPE_PUSH_PULL  = 0u,
    GPIO_DRV_OTYPE_OPEN_DRAIN = 1u
} gpio_drv_otype_t;

typedef enum
{
    GPIO_DRV_SPEED_LOW       = 0u,
    GPIO_DRV_SPEED_MEDIUM    = 1u,
    GPIO_DRV_SPEED_HIGH      = 2u,
    GPIO_DRV_SPEED_VERY_HIGH = 3u
} gpio_drv_speed_t;

typedef enum
{
    GPIO_DRV_PULL_NONE = 0u,
    GPIO_DRV_PULL_UP   = 1u,
    GPIO_DRV_PULL_DOWN = 2u
} gpio_drv_pull_t;

typedef struct
{
    gpio_drv_mode_t  mode;
    gpio_drv_otype_t otype;
    gpio_drv_speed_t speed;
    gpio_drv_pull_t  pull;
    uint8_t          alternate;
    bool             initial_level;
} gpio_drv_config_t;

void gpio_drv_clock_enable(const GPIO_TypeDef *port);
void gpio_drv_init(GPIO_TypeDef *port, uint16_t pin_mask, const gpio_drv_config_t *config);
void gpio_drv_get_config(const GPIO_TypeDef *port, uint8_t pin, gpio_drv_config_t *config);

bool     gpio_drv_read_pin(const GPIO_TypeDef *port, uint8_t pin);
uint16_t gpio_drv_read_port(const GPIO_TypeDef *port);

void gpio_drv_write_pin(GPIO_TypeDef *port, uint8_t pin, bool level);
void gpio_drv_write_masked(GPIO_TypeDef *port, uint16_t set_mask, uint16_t reset_mask);
void gpio_drv_toggle_pin(GPIO_TypeDef *port, uint8_t pin);

#endif /* GPIO_DRV_H */
