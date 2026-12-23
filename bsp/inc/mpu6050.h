#ifndef BSP_MPU6050_H
#define BSP_MPU6050_H

#include <stdint.h>
#include "i2c.h"

#define MPU6050_I2C_ADDR    0x68U
#define MPU6050_WHO_AM_I    0x68U

typedef struct {
    int16_t accel_x;
    int16_t accel_y;
    int16_t accel_z;
    int16_t temp_raw;
    int16_t gyro_x;
    int16_t gyro_y;
    int16_t gyro_z;
} MPU6050_RawData_t;

typedef struct {
    float accel_g_x;
    float accel_g_y;
    float accel_g_z;
    float temp_c;
    float gyro_dps_x;
    float gyro_dps_y;
    float gyro_dps_z;
} MPU6050_Data_t;

I2C_Status_t MPU6050_Init(void);
I2C_Status_t MPU6050_ReadRaw(MPU6050_RawData_t *raw);
I2C_Status_t MPU6050_ReadScaled(MPU6050_Data_t *data);

#endif /* BSP_MPU6050_H */
