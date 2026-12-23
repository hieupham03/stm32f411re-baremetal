#include "tim2.h"
#include "stm32f411xe.h"

static volatile uint32_t s_tim2_ticks    = 0U;
static TIM2_Callback_t   s_tim2_callback = 0;

void TIM2_Init_1ms(void) {
    /* 1. Enable TIM2 clock on APB1 (APB1 = 50 MHz -> TIM2CLK = 2 * 50 MHz = 100 MHz) */
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    /* 2. Stop timer while configuring */
    TIM2->CR1 = 0U;

    /* 3. 100 MHz / 100 = 1 MHz (1 us tick); 1000 ticks = 1 ms */
    TIM2->PSC = 100U - 1U;
    TIM2->ARR = 1000U - 1U;
    TIM2->CNT = 0U;

    /* 4. Generate update event to latch PSC/ARR, then clear UIF */
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR  = 0U;

    /* 5. Enable update interrupt and NVIC */
    TIM2->DIER |= TIM_DIER_UIE;
    NVIC_SetPriority(TIM2_IRQn, 3U);
    NVIC_EnableIRQ(TIM2_IRQn);

    /* 6. Enable auto-reload preload and start TIM2 */
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void TIM2_RegisterCallback(TIM2_Callback_t cb) {
    s_tim2_callback = cb;
}

uint32_t TIM2_GetTicks(void) {
    return s_tim2_ticks;
}

void TIM2_IRQHandler(void) {
    if (TIM2->SR & TIM_SR_UIF) {
        TIM2->SR &= ~TIM_SR_UIF;
        s_tim2_ticks++;
        if (s_tim2_callback != 0) {
            s_tim2_callback();
        }
    }
}
