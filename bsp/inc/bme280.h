#ifndef BSP_BME280_H
#define BSP_BME280_H

#include <stdint.h>
#include "i2c.h"

#define BME280_I2C_ADDR     0x76U
#define BME280_CHIP_ID      0x60U

typedef struct {
    int32_t  temp_c_x100;   /* Temperature in 0.01 deg C (e.g., 2540 = 25.40 C) */
    uint32_t press_pa;      /* Pressure in Pascals */
    uint32_t hum_pct_x100;  /* Relative humidity in 0.01 % (e.g., 5520 = 55.20 %) */
} BME280_Data_t;

I2C_Status_t BME280_Init(void);
I2C_Status_t BME280_Read(BME280_Data_t *out);

#endif /* BSP_BME280_H */
