#include "bme280.h"

#define BME280_REG_ID           0xD0U
#define BME280_REG_RESET        0xE0U
#define BME280_REG_CTRL_HUM     0xF2U
#define BME280_REG_CTRL_MEAS    0xF4U
#define BME280_REG_CONFIG       0xF5U
#define BME280_REG_PRESS_MSB    0xF7U
#define BME280_REG_CALIB_00     0x88U
#define BME280_REG_CALIB_H1     0xA1U
#define BME280_REG_CALIB_26     0xE1U

typedef struct {
    uint16_t dig_T1;
    int16_t  dig_T2;
    int16_t  dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2;
    int16_t  dig_P3;
    int16_t  dig_P4;
    int16_t  dig_P5;
    int16_t  dig_P6;
    int16_t  dig_P7;
    int16_t  dig_P8;
    int16_t  dig_P9;
    uint8_t  dig_H1;
    int16_t  dig_H2;
    uint8_t  dig_H3;
    int16_t  dig_H4;
    int16_t  dig_H5;
    int8_t   dig_H6;
} BME280_Calib_t;

static BME280_Calib_t s_cal;
static int32_t        s_t_fine = 0;

I2C_Status_t BME280_Init(void) {
    uint8_t chip_id = 0U;
    I2C_Status_t st = I2C1_MemRead(BME280_I2C_ADDR, BME280_REG_ID, &chip_id, 1U);
    if (st != I2C_OK) {
        return st;
    }
    if (chip_id != BME280_CHIP_ID) {
        return I2C_ERR_NACK;
    }

    /* Read factory calibration data */
    uint8_t c1[24];
    st = I2C1_MemRead(BME280_I2C_ADDR, BME280_REG_CALIB_00, c1, 24U);
    if (st != I2C_OK) { return st; }

    s_cal.dig_T1 = (uint16_t)((uint16_t)(c1[1]  << 8U) | c1[0]);
    s_cal.dig_T2 = (int16_t) ((uint16_t)(c1[3]  << 8U) | c1[2]);
    s_cal.dig_T3 = (int16_t) ((uint16_t)(c1[5]  << 8U) | c1[4]);
    s_cal.dig_P1 = (uint16_t)((uint16_t)(c1[7]  << 8U) | c1[6]);
    s_cal.dig_P2 = (int16_t) ((uint16_t)(c1[9]  << 8U) | c1[8]);
    s_cal.dig_P3 = (int16_t) ((uint16_t)(c1[11] << 8U) | c1[10]);
    s_cal.dig_P4 = (int16_t) ((uint16_t)(c1[13] << 8U) | c1[12]);
    s_cal.dig_P5 = (int16_t) ((uint16_t)(c1[15] << 8U) | c1[14]);
    s_cal.dig_P6 = (int16_t) ((uint16_t)(c1[17] << 8U) | c1[16]);
    s_cal.dig_P7 = (int16_t) ((uint16_t)(c1[19] << 8U) | c1[18]);
    s_cal.dig_P8 = (int16_t) ((uint16_t)(c1[21] << 8U) | c1[20]);
    s_cal.dig_P9 = (int16_t) ((uint16_t)(c1[23] << 8U) | c1[22]);

    st = I2C1_MemRead(BME280_I2C_ADDR, BME280_REG_CALIB_H1, &s_cal.dig_H1, 1U);
    if (st != I2C_OK) { return st; }

    uint8_t c2[7];
    st = I2C1_MemRead(BME280_I2C_ADDR, BME280_REG_CALIB_26, c2, 7U);
    if (st != I2C_OK) { return st; }

    s_cal.dig_H2 = (int16_t)((uint16_t)(c2[1] << 8U) | c2[0]);
    s_cal.dig_H3 = c2[2];
    s_cal.dig_H4 = (int16_t)((int16_t)(c2[3] << 4U) | (c2[4] & 0x0FU));
    s_cal.dig_H5 = (int16_t)((int16_t)(c2[5] << 4U) | ((c2[4] >> 4U) & 0x0FU));
    s_cal.dig_H6 = (int8_t)c2[6];

    /* Humidity oversampling x1 */
    uint8_t val = 0x01U;
    st = I2C1_MemWrite(BME280_I2C_ADDR, BME280_REG_CTRL_HUM, &val, 1U);
    if (st != I2C_OK) { return st; }

    /* Standby 500 ms, IIR filter x4 */
    val = (4U << 5U) | (2U << 2U);
    st = I2C1_MemWrite(BME280_I2C_ADDR, BME280_REG_CONFIG, &val, 1U);
    if (st != I2C_OK) { return st; }

    /* Temp x1, Press x1, Normal mode (11) */
    val = (1U << 5U) | (1U << 2U) | 0x03U;
    return I2C1_MemWrite(BME280_I2C_ADDR, BME280_REG_CTRL_MEAS, &val, 1U);
}

static int32_t bme280_comp_temp(int32_t adc_T) {
    int32_t var1 = ((((adc_T >> 3) - ((int32_t)s_cal.dig_T1 << 1))) * ((int32_t)s_cal.dig_T2)) >> 11;
    int32_t var2 = (((((adc_T >> 4) - ((int32_t)s_cal.dig_T1)) *
                      ((adc_T >> 4) - ((int32_t)s_cal.dig_T1))) >> 12) * ((int32_t)s_cal.dig_T3)) >> 14;
    s_t_fine = var1 + var2;
    return (s_t_fine * 5 + 128) >> 8;
}

static uint32_t bme280_comp_press(int32_t adc_P) {
    int64_t var1 = (int64_t)s_t_fine - 128000;
    int64_t var2 = var1 * var1 * (int64_t)s_cal.dig_P6;
    var2 = var2 + ((var1 * (int64_t)s_cal.dig_P5) << 17);
    var2 = var2 + (((int64_t)s_cal.dig_P4) << 35);
    var1 = ((var1 * var1 * (int64_t)s_cal.dig_P3) >> 8) + ((var1 * (int64_t)s_cal.dig_P2) << 12);
    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)s_cal.dig_P1) >> 33;
    if (var1 == 0) {
        return 0U;
    }
    int64_t p = 1048576 - adc_P;
    p = (((p << 31) - var2) * 3125) / var1;
    var1 = (((int64_t)s_cal.dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (((int64_t)s_cal.dig_P8) * p) >> 19;
    p = ((p + var1 + var2) >> 8) + (((int64_t)s_cal.dig_P7) << 4);
    return (uint32_t)(p >> 8);
}

static uint32_t bme280_comp_hum(int32_t adc_H) {
    int32_t v = s_t_fine - 76800;
    v = (((((adc_H << 14) - (((int32_t)s_cal.dig_H4) << 20) - (((int32_t)s_cal.dig_H5) * v)) + 16384) >> 15) *
         (((((((v * ((int32_t)s_cal.dig_H6)) >> 10) *
              (((v * ((int32_t)s_cal.dig_H3)) >> 11) + 32768)) >> 10) + 2097152) *
           ((int32_t)s_cal.dig_H2) + 8192) >> 14));
    v = v - (((((v >> 15) * (v >> 15)) >> 7) * ((int32_t)s_cal.dig_H1)) >> 4);
    if (v < 0) { v = 0; }
    if (v > 419430400) { v = 419430400; }
    /* Convert Q22.10 to 0.01 % units */
    return (uint32_t)(((uint64_t)(v >> 12) * 100ULL) >> 10);
}

I2C_Status_t BME280_Read(BME280_Data_t *out) {
    if (out == 0) {
        return I2C_ERR_BUS;
    }

    uint8_t raw[8];
    I2C_Status_t st = I2C1_MemRead(BME280_I2C_ADDR, BME280_REG_PRESS_MSB, raw, 8U);
    if (st != I2C_OK) {
        return st;
    }

    int32_t adc_P = (int32_t)(((uint32_t)raw[0] << 12U) | ((uint32_t)raw[1] << 4U) | ((uint32_t)raw[2] >> 4U));
    int32_t adc_T = (int32_t)(((uint32_t)raw[3] << 12U) | ((uint32_t)raw[4] << 4U) | ((uint32_t)raw[5] >> 4U));
    int32_t adc_H = (int32_t)(((uint32_t)raw[6] << 8U)  |  (uint32_t)raw[7]);

    out->temp_c_x100  = bme280_comp_temp(adc_T);
    out->press_pa     = bme280_comp_press(adc_P);
    out->hum_pct_x100 = bme280_comp_hum(adc_H);
    return I2C_OK;
}
