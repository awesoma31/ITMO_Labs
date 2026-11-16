#include "pca9538.h"
#include "i2c_bus.h"

#include <stddef.h>

bool pca9538_read(uint8_t dev_addr, pca9538_reg_t reg, uint8_t *value)
{
    return i2c_bus_reg_read(dev_addr, (uint8_t)reg, value, 1u);
}

bool pca9538_write(uint8_t dev_addr, pca9538_reg_t reg, uint8_t value)
{
    return i2c_bus_reg_write(dev_addr, (uint8_t)reg, &value, 1u);
}

static bool pca9538_modify(uint8_t dev_addr, pca9538_reg_t reg, uint8_t set_mask, uint8_t clear_mask)
{
    uint8_t value;

    if (!pca9538_read(dev_addr, reg, &value))
    {
        return false;
    }

    value = (uint8_t)((value | set_mask) & (uint8_t)~clear_mask);
    return pca9538_write(dev_addr, reg, value);
}

bool pca9538_make_outputs(uint8_t dev_addr, uint8_t pin_mask)
{
    return pca9538_modify(dev_addr, PCA9538_REG_CONFIG, 0u, pin_mask);
}

bool pca9538_set_pins(uint8_t dev_addr, uint8_t pin_mask, bool level)
{
    return level ? pca9538_modify(dev_addr, PCA9538_REG_OUTPUT, pin_mask, 0u)
                 : pca9538_modify(dev_addr, PCA9538_REG_OUTPUT, 0u, pin_mask);
}
