#include "stm32f4xx.h"

uint32_t SystemCoreClock = 100000000UL;

void SystemInit(void) {
    /* 1. Enable FPU (CP10 & CP11 full access) for -mfloat-abi=hard */
    SCB->CPACR |= ((3UL << (10U * 2U)) | (3UL << (11U * 2U)));
    __DSB();
    __ISB();

    /* 2. Enable Power controller clock & select Voltage Regulator Scale 1 (<= 100 MHz) */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    PWR->CR = (PWR->CR & ~PWR_CR_VOS) | PWR_CR_VOS;

    /* 3. Ensure HSI (16 MHz) is enabled and ready */
    RCC->CR |= RCC_CR_HSION;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0U) {
    }

    /* 4. Configure Flash prefetch, instruction/data cache, and 3 Wait States (100 MHz) */
    FLASH->ACR |= FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    FLASH->ACR &= ~FLASH_ACR_LATENCY;
    FLASH->ACR |= FLASH_ACR_LATENCY_3WS;

    /* 5. Configure bus prescalers: AHB = 100 MHz, APB1 = 50 MHz, APB2 = 100 MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    RCC->CFGR |= RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;

    /* 6. Configure Main PLL from HSI (16 MHz):
     *    VCO_in  = 16 MHz / PLLM(16) = 1 MHz
     *    VCO_out = 1 MHz * PLLN(400) = 400 MHz
     *    SYSCLK  = 400 MHz / PLLP(4) = 100 MHz  (PLLP bits = 0b01 -> div 4)
     *    USB/SDIO = 400 MHz / PLLQ(8) = 50 MHz
     */
    RCC->PLLCFGR = (16U << RCC_PLLCFGR_PLLM_Pos)
                 | (400U << RCC_PLLCFGR_PLLN_Pos)
                 | RCC_PLLCFGR_PLLP_0
                 | RCC_PLLCFGR_PLLSRC_HSI
                 | (8U << RCC_PLLCFGR_PLLQ_Pos);

    /* 7. Enable PLL and wait until locked */
    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0U) {
    }

    /* 8. Switch SYSCLK source to PLL and confirm */
    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {
    }

    SystemCoreClock = 100000000UL;
}
