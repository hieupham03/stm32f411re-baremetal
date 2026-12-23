#include "flash.h"
#include "stm32f411xe.h"

#define FLASH_KEY1_VAL      0x45670123UL
#define FLASH_KEY2_VAL      0xCDEF89ABUL

#define FLASH_SR_ALL_ERRORS (FLASH_SR_EOP | FLASH_SR_SOP | FLASH_SR_WRPERR | \
                             FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR)

static void flash_wait_busy(void) {
    while (FLASH->SR & FLASH_SR_BSY) {
    }
}

static Flash_Status_t flash_check_errors(void) {
    uint32_t sr = FLASH->SR;
    if (sr & (FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_PGPERR | FLASH_SR_PGSERR)) {
        FLASH->SR = FLASH_SR_ALL_ERRORS;
        return FLASH_ERR_HW;
    }
    return FLASH_OK;
}

void Flash_Unlock(void) {
    if (FLASH->CR & FLASH_CR_LOCK) {
        FLASH->KEYR = FLASH_KEY1_VAL;
        FLASH->KEYR = FLASH_KEY2_VAL;
    }
}

void Flash_Lock(void) {
    FLASH->CR |= FLASH_CR_LOCK;
}

Flash_Status_t Flash_EraseSector(uint8_t sector_num) {
    if (sector_num > FLASH_SECTOR_MAX) {
        return FLASH_ERR_PARAM;
    }

    flash_wait_busy();
    FLASH->SR = FLASH_SR_ALL_ERRORS;

    /* Select x32 parallelism (PSIZE = 10 for 2.7V..3.6V), SER=1, SNB=sector_num */
    FLASH->CR &= ~(FLASH_CR_PSIZE | FLASH_CR_SNB | FLASH_CR_PG);
    FLASH->CR |=  (2UL << FLASH_CR_PSIZE_Pos) |
                  ((uint32_t)sector_num << FLASH_CR_SNB_Pos) |
                  FLASH_CR_SER;

    /* Start erase */
    FLASH->CR |= FLASH_CR_STRT;
    flash_wait_busy();

    /* Clear SER bit */
    FLASH->CR &= ~FLASH_CR_SER;

    return flash_check_errors();
}

Flash_Status_t Flash_WriteWord(uint32_t address, uint32_t data) {
    if ((address & 0x3UL) != 0U) {
        return FLASH_ERR_PARAM;
    }

    flash_wait_busy();
    FLASH->SR = FLASH_SR_ALL_ERRORS;

    /* Select x32 parallelism and enable programming */
    FLASH->CR &= ~(FLASH_CR_PSIZE | FLASH_CR_SER);
    FLASH->CR |=  (2UL << FLASH_CR_PSIZE_Pos) | FLASH_CR_PG;

    *(volatile uint32_t *)address = data;
    __DSB();
    flash_wait_busy();

    FLASH->CR &= ~FLASH_CR_PG;

    Flash_Status_t st = flash_check_errors();
    if (st != FLASH_OK) {
        return st;
    }

    return (*(volatile uint32_t *)address == data) ? FLASH_OK : FLASH_ERR_VERIFY;
}

Flash_Status_t Flash_WriteBuffer(uint32_t address, const uint8_t *data, uint32_t len) {
    if ((data == 0) || ((address & 0x3UL) != 0U)) {
        return FLASH_ERR_PARAM;
    }

    uint32_t offset = 0U;
    while (offset < len) {
        uint32_t word = 0xFFFFFFFFUL;
        for (uint32_t b = 0U; (b < 4U) && ((offset + b) < len); b++) {
            word &= ~(0xFFUL << (b * 8U));
            word |= ((uint32_t)data[offset + b] << (b * 8U));
        }

        Flash_Status_t st = Flash_WriteWord(address + offset, word);
        if (st != FLASH_OK) {
            return st;
        }
        offset += 4U;
    }

    return FLASH_OK;
}

uint32_t Flash_ReadWord(uint32_t address) {
    return *(volatile uint32_t *)address;
}
