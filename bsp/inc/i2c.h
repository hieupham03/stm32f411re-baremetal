#ifndef BSP_I2C_H
#define BSP_I2C_H

#include <stdint.h>

typedef enum {
    I2C_OK          = 0,
    I2C_ERR_TIMEOUT = -1,
    I2C_ERR_NACK    = -2,
    I2C_ERR_BUS     = -3
} I2C_Status_t;

typedef enum {
    I2C_SPEED_100KHZ = 0,
    I2C_SPEED_400KHZ = 1
} I2C_Speed_t;

/**
 * @brief Initialize I2C1 Master on PB6 (SCL) and PB7 (SDA), AF4.
 */
void I2C1_Init(I2C_Speed_t speed);

/**
 * @brief Recover a locked I2C1 bus by clocking 9 dummy SCL pulses + STOP via GPIO,
 *        then resetting and re-initializing the I2C1 peripheral.
 */
void I2C1_BusRecover(void);

/**
 * @brief Write raw bytes to a 7-bit I2C slave address.
 */
I2C_Status_t I2C1_Write(uint8_t dev_addr_7bit, const uint8_t *data, uint16_t len);

/**
 * @brief Write bytes to a specific register of a 7-bit I2C slave.
 */
I2C_Status_t I2C1_MemWrite(uint8_t dev_addr_7bit, uint8_t reg_addr, const uint8_t *data, uint16_t len);

/**
 * @brief Read bytes from a specific register of a 7-bit I2C slave (Repeated START).
 */
I2C_Status_t I2C1_MemRead(uint8_t dev_addr_7bit, uint8_t reg_addr, uint8_t *data, uint16_t len);

#endif /* BSP_I2C_H */
