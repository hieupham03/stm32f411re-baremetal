#ifndef BSP_TIM1_PWM_H
#define BSP_TIM1_PWM_H

#include <stdint.h>

/**
 * @brief Initialize TIM1 Channel 1 PWM output on PA8 (AF1).
 * @param freq_hz Desired PWM frequency in Hz (recommended: 100 .. 50000 Hz).
 */
void TIM1_PWM_Init(uint32_t freq_hz);

/**
 * @brief Set PWM duty cycle on TIM1 CH1 (PA8).
 * @param duty_percent Duty cycle 0..100 (%).
 */
void TIM1_PWM_SetDuty(uint8_t duty_percent);

#endif /* BSP_TIM1_PWM_H */
