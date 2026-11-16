#ifndef PCA9538_H
#define PCA9538_H

#include <stdbool.h>
#include <stdint.h>

#define PCA9538_ADDR_SIGNALS   0xE0u
#define PCA9538_ADDR_KEYBOARD  0xE2u

typedef enum
{
    PCA9538_REG_INPUT    = 0x00u,
    PCA9538_REG_OUTPUT   = 0x01u,
    PCA9538_REG_POLARITY = 0x02u,
    PCA9538_REG_CONFIG   = 0x03u
} pca9538_reg_t;

bool pca9538_read(uint8_t dev_addr, pca9538_reg_t reg, uint8_t *value);
bool pca9538_write(uint8_t dev_addr, pca9538_reg_t reg, uint8_t value);

bool pca9538_make_outputs(uint8_t dev_addr, uint8_t pin_mask);

bool pca9538_set_pins(uint8_t dev_addr, uint8_t pin_mask, bool level);

#endif
