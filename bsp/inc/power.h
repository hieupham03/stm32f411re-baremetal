#ifndef BSP_POWER_H
#define BSP_POWER_H

/**
 * @brief Enter Cortex-M4 Sleep Mode (WFI) until any enabled interrupt fires.
 */
void Power_EnterSleep(void);

/**
 * @brief Enter Sleep Mode with SysTick temporarily paused so only external
 *        interrupts (such as EXTI13 Blue User Button on PC13) wake the CPU.
 */
void Power_EnterSleepUntilEXTI(void);

#endif /* BSP_POWER_H */
