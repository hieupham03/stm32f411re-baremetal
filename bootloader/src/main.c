#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "gpio.h"
#include "systick.h"
#include "button.h"
#include "uart.h"
#include "flash.h"
#include "crc32.h"

#define OTA_APP_MAX_SIZE    (368UL * 1024UL) /* Sectors 1..6 (0x08004000..0x0805FFFF) */
#define OTA_CHUNK_SIZE      64U
#define OTA_WAIT_TRIGGER_MS 2000U
#define OTA_BYTE_TIMEOUT_MS 3000U

#define OTA_CMD_TRIGGER     'U'
#define OTA_RSP_READY       'R'
#define OTA_RSP_ACK         'A'
#define OTA_RSP_NACK        'N'
#define OTA_RSP_DONE        'D'
#define OTA_RSP_ERR         'E'

/* STM32F411RE Sector boundaries for Sectors 1..6 */
static const uint32_t s_sector_start[7] = {
    0x08000000UL, /* Sector 0: 16 KB (Bootloader) */
    0x08004000UL, /* Sector 1: 16 KB */
    0x08008000UL, /* Sector 2: 16 KB */
    0x0800C000UL, /* Sector 3: 16 KB */
    0x08010000UL, /* Sector 4: 64 KB */
    0x08020000UL, /* Sector 5: 128 KB */
    0x08040000UL  /* Sector 6: 128 KB */
};

static bool uart_read_byte_timeout(uint8_t *out, uint32_t timeout_ms) {
    uint32_t start = get_tick();
    while (1) {
        uint32_t sr = USART2->SR;
        if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
            *out = (uint8_t)(USART2->DR & 0xFFU);
            return true;
        }
        if ((get_tick() - start) >= timeout_ms) {
            return false;
        }
    }
}

static bool uart_wait_for_trigger(uint32_t window_ms) {
    uint32_t start = get_tick();
    uint8_t ch = 0U;
    while ((get_tick() - start) < window_ms) {
        uint32_t sr = USART2->SR;
        if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
            ch = (uint8_t)(USART2->DR & 0xFFU);
            if (ch == OTA_CMD_TRIGGER) {
                return true;
            }
        }
    }
    return false;
}

static bool uart_read_u32_le(uint32_t *out, uint32_t timeout_ms) {
    uint8_t b[4];
    for (uint8_t i = 0U; i < 4U; i++) {
        if (!uart_read_byte_timeout(&b[i], timeout_ms)) {
            return false;
        }
    }
    *out = ((uint32_t)b[0])        |
           ((uint32_t)b[1] << 8U)  |
           ((uint32_t)b[2] << 16U) |
           ((uint32_t)b[3] << 24U);
    return true;
}

static bool app_is_valid(void) {
    uint32_t app_sp    = Flash_ReadWord(FLASH_APP_ADDR);
    uint32_t app_reset = Flash_ReadWord(FLASH_APP_ADDR + 4U);

    /* Validate initial MSP is inside 128 KB SRAM and Reset_Handler is inside App Flash */
    bool sp_ok    = (app_sp >= 0x20000000UL) && (app_sp <= 0x20020000UL);
    bool reset_ok = (app_reset >= FLASH_APP_ADDR) && (app_reset < FLASH_CONFIG_ADDR) && ((app_reset & 1UL) != 0U);
    return sp_ok && reset_ok;
}

static void jump_to_application(void) {
    uint32_t app_sp    = Flash_ReadWord(FLASH_APP_ADDR);
    uint32_t app_reset = Flash_ReadWord(FLASH_APP_ADDR + 4U);
    void (*app_entry)(void) = (void (*)(void))app_reset;

    __disable_irq();

    /* Stop SysTick and clear pending interrupts before handoff */
    SysTick->CTRL = 0U;
    SysTick->LOAD = 0U;
    SysTick->VAL  = 0U;

    for (uint32_t i = 0U; i < 8U; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    /* Relocate Vector Table to Application base (0x08004000) */
    SCB->VTOR = FLASH_APP_ADDR;
    __DSB();
    __ISB();

    /* Set Application Main Stack Pointer and branch to Application Reset_Handler */
    __set_MSP(app_sp);
    __enable_irq();
    app_entry();

    while (1) {
    }
}

static bool ota_erase_app_region(uint32_t fw_size) {
    uint32_t end_addr = FLASH_APP_ADDR + fw_size;
    for (uint8_t sec = 1U; sec <= 6U; sec++) {
        if (s_sector_start[sec] < end_addr) {
            if (Flash_EraseSector(sec) != FLASH_OK) {
                return false;
            }
        }
    }
    return true;
}

static bool ota_receive_firmware(void) {
    UART2_WriteChar(OTA_RSP_READY);

    /* 1. Receive 4-byte little-endian firmware size */
    uint32_t fw_size = 0U;
    if (!uart_read_u32_le(&fw_size, OTA_BYTE_TIMEOUT_MS) ||
        (fw_size == 0U) || (fw_size > OTA_APP_MAX_SIZE)) {
        UART2_WriteChar(OTA_RSP_ERR);
        return false;
    }

    /* 2. Erase required App sectors */
    Flash_Unlock();
    if (!ota_erase_app_region(fw_size)) {
        Flash_Lock();
        UART2_WriteChar(OTA_RSP_ERR);
        return false;
    }
    UART2_WriteChar(OTA_RSP_ACK);

    /* 3. Receive firmware in 64-byte chunks with per-chunk XOR checksum + ACK/NACK */
    uint32_t received = 0U;
    uint8_t  chunk[OTA_CHUNK_SIZE];

    while (received < fw_size) {
        uint32_t remain    = fw_size - received;
        uint32_t chunk_len = (remain > OTA_CHUNK_SIZE) ? OTA_CHUNK_SIZE : remain;
        uint8_t  calc_xor  = 0U;

        for (uint32_t i = 0U; i < chunk_len; i++) {
            if (!uart_read_byte_timeout(&chunk[i], OTA_BYTE_TIMEOUT_MS)) {
                Flash_Lock();
                UART2_WriteChar(OTA_RSP_ERR);
                return false;
            }
            calc_xor ^= chunk[i];
        }

        uint8_t rx_xor = 0U;
        if (!uart_read_byte_timeout(&rx_xor, OTA_BYTE_TIMEOUT_MS)) {
            Flash_Lock();
            UART2_WriteChar(OTA_RSP_ERR);
            return false;
        }

        if (rx_xor != calc_xor) {
            UART2_WriteChar(OTA_RSP_NACK);
            continue;
        }

        if (Flash_WriteBuffer(FLASH_APP_ADDR + received, chunk, chunk_len) != FLASH_OK) {
            Flash_Lock();
            UART2_WriteChar(OTA_RSP_ERR);
            return false;
        }

        received += chunk_len;
        GPIO_ToggleLED();
        UART2_WriteChar(OTA_RSP_ACK);
    }

    Flash_Lock();

    /* 4. Receive expected IEEE CRC32 and verify written Flash image */
    uint32_t expected_crc = 0U;
    if (!uart_read_u32_le(&expected_crc, OTA_BYTE_TIMEOUT_MS)) {
        UART2_WriteChar(OTA_RSP_ERR);
        return false;
    }

    uint32_t actual_crc = CRC32_Calculate((const uint8_t *)FLASH_APP_ADDR, fw_size);
    if (actual_crc != expected_crc) {
        UART2_WriteChar(OTA_RSP_ERR);
        return false;
    }

    UART2_WriteChar(OTA_RSP_DONE);
    delay_ms(20U);
    return true;
}

int main(void) {
    SysTick_Init(100000000UL);
    GPIO_InitLED();
    Button_Init();
    UART2_Init(115200UL);

    UART2_WriteString("\r\n[BOOT] STM32F411RE Bare-Metal Bootloader v1.0\r\n");

    /* Hold Blue Button (PC13) at reset to force OTA mode, or wait 2s for 'U' */
    bool force_ota = (Button_ReadState() == BUTTON_PRESSED);

    if (force_ota) {
        UART2_WriteString("[BOOT] Button held -> Waiting for OTA trigger ('U')...\r\n");
        while (1) {
            if (uart_wait_for_trigger(500U)) {
                if (ota_receive_firmware() && app_is_valid()) {
                    jump_to_application();
                }
            }
            GPIO_ToggleLED();
        }
    }

    if (uart_wait_for_trigger(OTA_WAIT_TRIGGER_MS)) {
        if (ota_receive_firmware() && app_is_valid()) {
            jump_to_application();
        }
    }

    if (app_is_valid()) {
        UART2_WriteString("[BOOT] Jumping to Application @ 0x08004000...\r\n");
        delay_ms(10U);
        jump_to_application();
    }

    /* No valid application present: wait forever for OTA */
    UART2_WriteString("[BOOT] No valid App found. Listening for OTA...\r\n");
    while (1) {
        if (uart_wait_for_trigger(200U)) {
            if (ota_receive_firmware() && app_is_valid()) {
                jump_to_application();
            }
        }
        GPIO_ToggleLED();
    }
}
