#ifndef BSP_FLASH_H
#define BSP_FLASH_H

#include <stdint.h>

#define FLASH_BASE_ADDR         0x08000000UL
#define FLASH_BOOT_ADDR         0x08000000UL  /* Sector 0: 16 KB */
#define FLASH_APP_ADDR          0x08004000UL  /* Sector 1..6: App region */
#define FLASH_CONFIG_ADDR       0x08060000UL  /* Sector 7: 128 KB user config */
#define FLASH_SECTOR_MAX        7U

typedef enum {
    FLASH_OK          = 0,
    FLASH_ERR_PARAM   = -1,
    FLASH_ERR_HW      = -2,
    FLASH_ERR_VERIFY  = -3
} Flash_Status_t;

void Flash_Unlock(void);
void Flash_Lock(void);

/**
 * @brief Erase a single Flash sector (0..7) on STM32F411RE.
 */
Flash_Status_t Flash_EraseSector(uint8_t sector_num);

/**
 * @brief Write a 32-bit word to a 4-byte aligned Flash address.
 */
Flash_Status_t Flash_WriteWord(uint32_t address, uint32_t data);

/**
 * @brief Write an arbitrary byte buffer (padded with 0xFF to 4-byte boundary) to Flash.
 */
Flash_Status_t Flash_WriteBuffer(uint32_t address, const uint8_t *data, uint32_t len);

/**
 * @brief Read a 32-bit word from Flash.
 */
uint32_t Flash_ReadWord(uint32_t address);

#endif /* BSP_FLASH_H */
