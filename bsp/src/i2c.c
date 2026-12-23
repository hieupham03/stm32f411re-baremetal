#include "i2c.h"
#include "systick.h"
#include "stm32f411xe.h"

#define I2C_TIMEOUT_MS      20U
#define I2C_PCLK1_MHZ       50U

static I2C_Speed_t s_i2c1_speed = I2C_SPEED_100KHZ;

static void i2c1_short_delay(void) {
    /* ~5 us busy delay at 100 MHz for 100 kHz bit-bang bus recovery */
    for (volatile uint32_t i = 0U; i < 150U; i++) {
        __NOP();
    }
}

static void i2c1_config_pins_af(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;

    /* PB6 (SCL), PB7 (SDA): Alternate Function (10), Open-Drain, Very High Speed, Pull-up */
    GPIOB->MODER   &= ~((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOB->MODER   |=  ((2UL << (6U * 2U)) | (2UL << (7U * 2U)));
    GPIOB->OTYPER  |=  ((1UL << 6U) | (1UL << 7U));
    GPIOB->OSPEEDR |=  ((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOB->PUPDR   &= ~((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOB->PUPDR   |=  ((1UL << (6U * 2U)) | (1UL << (7U * 2U)));

    /* AF4 for PB6 and PB7 in AFR[0] */
    GPIOB->AFR[0]  &= ~((0xFUL << (6U * 4U)) | (0xFUL << (7U * 4U)));
    GPIOB->AFR[0]  |=  ((4UL   << (6U * 4U)) | (4UL   << (7U * 4U)));
}

static I2C_Status_t i2c1_wait_flag_sr1(uint32_t flag) {
    uint32_t start = get_tick();
    while ((I2C1->SR1 & flag) == 0U) {
        if (I2C1->SR1 & I2C_SR1_AF) {
            I2C1->SR1 &= ~I2C_SR1_AF;
            I2C1->CR1 |= I2C_CR1_STOP;
            return I2C_ERR_NACK;
        }
        if ((get_tick() - start) >= I2C_TIMEOUT_MS) {
            I2C1->CR1 |= I2C_CR1_STOP;
            return I2C_ERR_TIMEOUT;
        }
    }
    return I2C_OK;
}

static I2C_Status_t i2c1_wait_not_busy(void) {
    uint32_t start = get_tick();
    while (I2C1->SR2 & I2C_SR2_BUSY) {
        if ((get_tick() - start) >= I2C_TIMEOUT_MS) {
            I2C1_BusRecover();
            return I2C_ERR_BUS;
        }
    }
    return I2C_OK;
}

void I2C1_Init(I2C_Speed_t speed) {
    s_i2c1_speed = speed;

    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    i2c1_config_pins_af();

    /* Software reset I2C1 */
    I2C1->CR1 |=  I2C_CR1_SWRST;
    I2C1->CR1 &= ~I2C_CR1_SWRST;

    /* Peripheral clock frequency = 50 MHz (APB1) */
    I2C1->CR2 = I2C_PCLK1_MHZ;

    if (speed == I2C_SPEED_400KHZ) {
        /* Fast mode 400 kHz, DUTY = 0 (Tlow = 2 * Thigh): CCR = 50MHz / (3 * 400kHz) = 42 */
        I2C1->CCR   = I2C_CCR_FS | 42U;
        I2C1->TRISE = 16U; /* (300ns / 20ns) + 1 */
    } else {
        /* Standard mode 100 kHz: CCR = 50MHz / (2 * 100kHz) = 250 */
        I2C1->CCR   = 250U;
        I2C1->TRISE = 51U; /* (1000ns / 20ns) + 1 */
    }

    I2C1->CR1 = I2C_CR1_PE;
}

void I2C1_BusRecover(void) {
    /* 1. Disable I2C1 peripheral */
    I2C1->CR1 &= ~I2C_CR1_PE;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;

    /* 2. Switch PB6 (SCL) & PB7 (SDA) to GPIO Open-Drain Output, initially HIGH */
    GPIOB->BSRR = (1UL << 6U) | (1UL << 7U);
    GPIOB->MODER  &= ~((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOB->MODER  |=  ((1UL << (6U * 2U)) | (1UL << (7U * 2U)));
    GPIOB->OTYPER |=  ((1UL << 6U) | (1UL << 7U));
    GPIOB->PUPDR  &= ~((3UL << (6U * 2U)) | (3UL << (7U * 2U)));
    GPIOB->PUPDR  |=  ((1UL << (6U * 2U)) | (1UL << (7U * 2U)));

    /* 3. Clock up to 9 dummy SCL pulses until SDA is released HIGH by stuck slave */
    for (uint8_t i = 0U; i < 9U; i++) {
        if (GPIOB->IDR & (1UL << 7U)) {
            break;
        }
        GPIOB->BSRR = (1UL << (6U + 16U)); /* SCL LOW */
        i2c1_short_delay();
        GPIOB->BSRR = (1UL << 6U);         /* SCL HIGH */
        i2c1_short_delay();
    }

    /* 4. Generate manual STOP condition: SDA LOW -> SCL HIGH -> SDA HIGH */
    GPIOB->BSRR = (1UL << (7U + 16U)); /* SDA LOW */
    i2c1_short_delay();
    GPIOB->BSRR = (1UL << 6U);         /* SCL HIGH */
    i2c1_short_delay();
    GPIOB->BSRR = (1UL << 7U);         /* SDA HIGH */
    i2c1_short_delay();

    /* 5. Re-initialize I2C1 peripheral in AF4 mode */
    I2C1_Init(s_i2c1_speed);
}

I2C_Status_t I2C1_Write(uint8_t dev_addr_7bit, const uint8_t *data, uint16_t len) {
    I2C_Status_t st = i2c1_wait_not_busy();
    if (st != I2C_OK) {
        return st;
    }

    I2C1->CR1 |= I2C_CR1_START;
    st = i2c1_wait_flag_sr1(I2C_SR1_SB);
    if (st != I2C_OK) {
        return st;
    }

    I2C1->DR = (uint32_t)(dev_addr_7bit << 1U);
    st = i2c1_wait_flag_sr1(I2C_SR1_ADDR);
    if (st != I2C_OK) {
        return st;
    }
    (void)I2C1->SR1;
    (void)I2C1->SR2;

    for (uint16_t i = 0U; i < len; i++) {
        st = i2c1_wait_flag_sr1(I2C_SR1_TXE);
        if (st != I2C_OK) {
            return st;
        }
        I2C1->DR = data[i];
    }

    st = i2c1_wait_flag_sr1(I2C_SR1_BTF);
    I2C1->CR1 |= I2C_CR1_STOP;
    return st;
}

I2C_Status_t I2C1_MemWrite(uint8_t dev_addr_7bit, uint8_t reg_addr, const uint8_t *data, uint16_t len) {
    I2C_Status_t st = i2c1_wait_not_busy();
    if (st != I2C_OK) {
        return st;
    }

    I2C1->CR1 |= I2C_CR1_START;
    st = i2c1_wait_flag_sr1(I2C_SR1_SB);
    if (st != I2C_OK) {
        return st;
    }

    I2C1->DR = (uint32_t)(dev_addr_7bit << 1U);
    st = i2c1_wait_flag_sr1(I2C_SR1_ADDR);
    if (st != I2C_OK) {
        return st;
    }
    (void)I2C1->SR1;
    (void)I2C1->SR2;

    st = i2c1_wait_flag_sr1(I2C_SR1_TXE);
    if (st != I2C_OK) {
        return st;
    }
    I2C1->DR = reg_addr;

    for (uint16_t i = 0U; i < len; i++) {
        st = i2c1_wait_flag_sr1(I2C_SR1_TXE);
        if (st != I2C_OK) {
            return st;
        }
        I2C1->DR = data[i];
    }

    st = i2c1_wait_flag_sr1(I2C_SR1_BTF);
    I2C1->CR1 |= I2C_CR1_STOP;
    return st;
}

I2C_Status_t I2C1_MemRead(uint8_t dev_addr_7bit, uint8_t reg_addr, uint8_t *data, uint16_t len) {
    if ((data == 0) || (len == 0U)) {
        return I2C_OK;
    }

    I2C_Status_t st = i2c1_wait_not_busy();
    if (st != I2C_OK) {
        return st;
    }

    /* Phase 1: Write register address */
    I2C1->CR1 |= I2C_CR1_START;
    st = i2c1_wait_flag_sr1(I2C_SR1_SB);
    if (st != I2C_OK) {
        return st;
    }

    I2C1->DR = (uint32_t)(dev_addr_7bit << 1U);
    st = i2c1_wait_flag_sr1(I2C_SR1_ADDR);
    if (st != I2C_OK) {
        return st;
    }
    (void)I2C1->SR1;
    (void)I2C1->SR2;

    st = i2c1_wait_flag_sr1(I2C_SR1_TXE);
    if (st != I2C_OK) {
        return st;
    }
    I2C1->DR = reg_addr;
    st = i2c1_wait_flag_sr1(I2C_SR1_BTF);
    if (st != I2C_OK) {
        return st;
    }

    /* Phase 2: Repeated START for Read */
    I2C1->CR1 |= I2C_CR1_ACK | I2C_CR1_START;
    st = i2c1_wait_flag_sr1(I2C_SR1_SB);
    if (st != I2C_OK) {
        return st;
    }

    I2C1->DR = (uint32_t)((dev_addr_7bit << 1U) | 1U);
    st = i2c1_wait_flag_sr1(I2C_SR1_ADDR);
    if (st != I2C_OK) {
        return st;
    }

    if (len == 1U) {
        I2C1->CR1 &= ~I2C_CR1_ACK;
        (void)I2C1->SR1;
        (void)I2C1->SR2;
        I2C1->CR1 |= I2C_CR1_STOP;

        st = i2c1_wait_flag_sr1(I2C_SR1_RXNE);
        if (st != I2C_OK) {
            return st;
        }
        data[0] = (uint8_t)I2C1->DR;
    } else {
        (void)I2C1->SR1;
        (void)I2C1->SR2;

        for (uint16_t i = 0U; i < len; i++) {
            if (i == (len - 1U)) {
                I2C1->CR1 &= ~I2C_CR1_ACK;
                I2C1->CR1 |= I2C_CR1_STOP;
            }
            st = i2c1_wait_flag_sr1(I2C_SR1_RXNE);
            if (st != I2C_OK) {
                return st;
            }
            data[i] = (uint8_t)I2C1->DR;
        }
    }

    return I2C_OK;
}
