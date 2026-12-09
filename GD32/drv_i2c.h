#pragma once

void i2c_init(void);
void i2c_reset_bus(void);
bool i2c_write(const uint8_t address, const uint8_t *buffer, const size_t len);
bool i2c_read(const uint8_t address, uint8_t *buffer, const size_t len);
