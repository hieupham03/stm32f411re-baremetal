#include "mpu6050.h"

#define MPU6050_REG_SMPLRT_DIV   0x19U
#define MPU6050_REG_CONFIG       0x1AU
#define MPU6050_REG_GYRO_CONFIG  0x1BU
#define MPU6050_REG_ACCEL_CONFIG 0x1CU
#define MPU6050_REG_ACCEL_XOUT_H 0x3BU
#define MPU6050_REG_PWR_MGMT_1   0x6BU
#define MPU6050_REG_WHO_AM_I     0x75U

I2C_Status_t MPU6050_Init(void) {
    uint8_t who_am_i = 0U;
    I2C_Status_t st = I2C1_MemRead(MPU6050_I2C_ADDR, MPU6050_REG_WHO_AM_I, &who_am_i, 1U);
    if (st != I2C_OK) {
        return st;
    }
    if (who_am_i != MPU6050_WHO_AM_I) {
        return I2C_ERR_NACK;
    }

    /* Wake up device (CLKSEL = PLL X-axis gyro) */
    uint8_t val = 0x01U;
    st = I2C1_MemWrite(MPU6050_I2C_ADDR, MPU6050_REG_PWR_MGMT_1, &val, 1U);
    if (st != I2C_OK) { return st; }

    /* Sample rate divider = 7 (125 Hz with DLPF enabled) */
    val = 0x07U;
    st = I2C1_MemWrite(MPU6050_I2C_ADDR, MPU6050_REG_SMPLRT_DIV, &val, 1U);
    if (st != I2C_OK) { return st; }

    /* DLPF ~44 Hz */
    val = 0x03U;
    st = I2C1_MemWrite(MPU6050_I2C_ADDR, MPU6050_REG_CONFIG, &val, 1U);
    if (st != I2C_OK) { return st; }

    /* Accel +/-2g (16384 LSB/g), Gyro +/-250 dps (131 LSB/dps) */
    val = 0x00U;
    st = I2C1_MemWrite(MPU6050_I2C_ADDR, MPU6050_REG_ACCEL_CONFIG, &val, 1U);
    if (st != I2C_OK) { return st; }

    return I2C1_MemWrite(MPU6050_I2C_ADDR, MPU6050_REG_GYRO_CONFIG, &val, 1U);
}

I2C_Status_t MPU6050_ReadRaw(MPU6050_RawData_t *raw) {
    if (raw == 0) {
        return I2C_ERR_BUS;
    }

    uint8_t buf[14];
    I2C_Status_t st = I2C1_MemRead(MPU6050_I2C_ADDR, MPU6050_REG_ACCEL_XOUT_H, buf, 14U);
    if (st != I2C_OK) {
        return st;
    }

    raw->accel_x  = (int16_t)((uint16_t)(buf[0]  << 8U) | buf[1]);
    raw->accel_y  = (int16_t)((uint16_t)(buf[2]  << 8U) | buf[3]);
    raw->accel_z  = (int16_t)((uint16_t)(buf[4]  << 8U) | buf[5]);
    raw->temp_raw = (int16_t)((uint16_t)(buf[6]  << 8U) | buf[7]);
    raw->gyro_x   = (int16_t)((uint16_t)(buf[8]  << 8U) | buf[9]);
    raw->gyro_y   = (int16_t)((uint16_t)(buf[10] << 8U) | buf[11]);
    raw->gyro_z   = (int16_t)((uint16_t)(buf[12] << 8U) | buf[13]);
    return I2C_OK;
}

I2C_Status_t MPU6050_ReadScaled(MPU6050_Data_t *data) {
    if (data == 0) {
        return I2C_ERR_BUS;
    }

    MPU6050_RawData_t raw;
    I2C_Status_t st = MPU6050_ReadRaw(&raw);
    if (st != I2C_OK) {
        return st;
    }

    data->accel_g_x  = (float)raw.accel_x / 16384.0f;
    data->accel_g_y  = (float)raw.accel_y / 16384.0f;
    data->accel_g_z  = (float)raw.accel_z / 16384.0f;
    data->temp_c     = ((float)raw.temp_raw / 340.0f) + 36.53f;
    data->gyro_dps_x = (float)raw.gyro_x / 131.0f;
    data->gyro_dps_y = (float)raw.gyro_y / 131.0f;
    data->gyro_dps_z = (float)raw.gyro_z / 131.0f;
    return I2C_OK;
}
