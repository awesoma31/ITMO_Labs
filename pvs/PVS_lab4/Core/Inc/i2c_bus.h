#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdbool.h>
#include <stdint.h>

bool i2c_bus_init(void);

void i2c_bus_lock(void);
void i2c_bus_unlock(void);

bool i2c_bus_write(uint8_t dev_addr, const uint8_t *data, uint16_t len);
bool i2c_bus_reg_write(uint8_t dev_addr, uint8_t reg, const uint8_t *data, uint16_t len);
bool i2c_bus_reg_read(uint8_t dev_addr, uint8_t reg, uint8_t *data, uint16_t len);

uint32_t i2c_bus_error_count(void);

#endif
