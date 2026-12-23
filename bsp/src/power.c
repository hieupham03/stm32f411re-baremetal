#include "power.h"
#include "stm32f411xe.h"

void Power_EnterSleep(void) {
    /* Clear SLEEPDEEP so WFI enters normal Sleep Mode (CPU clock halted, peripherals active) */
    SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
    __DSB();
    __WFI();
    __ISB();
}

void Power_EnterSleepUntilEXTI(void) {
    /* Pause SysTick interrupt so 1 ms ticks do not immediately wake the core */
    uint32_t systick_ctrl = SysTick->CTRL;
    SysTick->CTRL = systick_ctrl & ~SysTick_CTRL_TICKINT_Msk;

    SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
    __DSB();
    __WFI();
    __ISB();

    /* Restore SysTick interrupt upon wakeup (e.g., EXTI13 PC13 button press) */
    SysTick->CTRL = systick_ctrl;
}
