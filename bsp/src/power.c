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
    /* Pause periodic timer interrupts (SysTick & TIM2) so only EXTI wakes the CPU */
    uint32_t systick_ctrl = SysTick->CTRL;
    uint32_t tim2_dier    = TIM2->DIER;

    SysTick->CTRL = systick_ctrl & ~SysTick_CTRL_TICKINT_Msk;
    TIM2->DIER    = tim2_dier & ~TIM_DIER_UIE;
    TIM2->SR     &= ~TIM_SR_UIF;
    NVIC_ClearPendingIRQ(TIM2_IRQn);

    SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
    __DSB();
    __WFI();
    __ISB();

    /* Restore periodic timer interrupts upon wakeup (e.g., EXTI13 PC13 button press) */
    TIM2->DIER    = tim2_dier;
    SysTick->CTRL = systick_ctrl;
}
