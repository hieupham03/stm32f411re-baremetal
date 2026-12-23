#include "tim1_pwm.h"
#include "stm32f411xe.h"

static uint32_t s_pwm_arr = 999U;

void TIM1_PWM_Init(uint32_t freq_hz) {
    if (freq_hz == 0U) {
        freq_hz = 1000U;
    }

    /* 1. Enable GPIOA and TIM1 clocks (APB2 = 100 MHz -> TIM1CLK = 100 MHz) */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;

    /* 2. Configure PA8 as Alternate Function AF1 (TIM1_CH1), high speed, push-pull */
    GPIOA->MODER   &= ~(3UL << (8U * 2U));
    GPIOA->MODER   |=  (2UL << (8U * 2U));
    GPIOA->OSPEEDR |=  (3UL << (8U * 2U));
    GPIOA->OTYPER  &= ~(1UL << 8U);
    GPIOA->PUPDR   &= ~(3UL << (8U * 2U));

    /* AFR[1] covers pins 8..15 -> pin 8 is bits [3:0] */
    GPIOA->AFR[1]  &= ~(0xFUL << 0U);
    GPIOA->AFR[1]  |=  (1UL   << 0U); /* AF1 = TIM1 */

    /* 3. Timer base: 100 MHz / 100 = 1 MHz timer tick */
    uint32_t period = 1000000UL / freq_hz;
    if (period < 2U) {
        period = 2U;
    }
    if (period > 65536U) {
        period = 65536U;
    }
    s_pwm_arr = period - 1U;

    TIM1->CR1  = 0U;
    TIM1->PSC  = 100U - 1U;
    TIM1->ARR  = s_pwm_arr;
    TIM1->CCR1 = 0U;

    /* 4. Configure CH1 in PWM Mode 1 (OC1M = 110) with preload enabled (OC1PE = 1) */
    TIM1->CCMR1 &= ~(TIM_CCMR1_OC1M | TIM_CCMR1_CC1S);
    TIM1->CCMR1 |=  (6UL << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;

    /* 5. Enable CH1 output (active high) */
    TIM1->CCER  |= TIM_CCER_CC1E;

    /* 6. Advanced Timer requirement: Main Output Enable (MOE) */
    TIM1->BDTR  |= TIM_BDTR_MOE;

    /* 7. Latch preload registers and start TIM1 */
    TIM1->EGR    = TIM_EGR_UG;
    TIM1->CR1    = TIM_CR1_ARPE | TIM_CR1_CEN;
}

void TIM1_PWM_SetDuty(uint8_t duty_percent) {
    if (duty_percent > 100U) {
        duty_percent = 100U;
    }
    TIM1->CCR1 = ((s_pwm_arr + 1U) * (uint32_t)duty_percent) / 100U;
}
