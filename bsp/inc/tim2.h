#ifndef BSP_TIM2_H
#define BSP_TIM2_H

#include <stdint.h>

typedef void (*TIM2_Callback_t)(void);

/**
 * @brief Initialize TIM2 for periodic 1 ms update interrupts (TIM2CLK = 100 MHz).
 */
void TIM2_Init_1ms(void);

/**
 * @brief Register an optional callback invoked from TIM2_IRQHandler every 1 ms.
 */
void TIM2_RegisterCallback(TIM2_Callback_t cb);

/**
 * @brief Return total number of 1 ms TIM2 interrupts elapsed since init.
 */
uint32_t TIM2_GetTicks(void);

#endif /* BSP_TIM2_H */
