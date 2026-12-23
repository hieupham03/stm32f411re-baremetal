#include "stm32f4xx.h"
#include "button.h"
#include "systick.h"

#define BUTTON_DEBOUNCE_MS 50U

static volatile uint8_t  g_button_pressed_flag = 0U;
static volatile uint32_t g_button_press_count  = 0U;
static Button_Callback_t g_button_callback     = 0;

void Button_Init(void) {
    /* 1. Enable GPIOC and SYSCFG clocks */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    /* 2. Configure PC13 as input with pull-up (Nucleo B1 is active-low) */
    GPIOC->MODER &= ~(3UL << (13U * 2U));
    GPIOC->PUPDR &= ~(3UL << (13U * 2U));
    GPIOC->PUPDR |=  (1UL << (13U * 2U));

    /* 3. Route PC13 to EXTI13 via SYSCFG_EXTICR4 (index 3, bits [7:4] = 0b0010) */
    SYSCFG->EXTICR[3] &= ~(0xFUL << 4U);
    SYSCFG->EXTICR[3] |=  (0x2UL << 4U);

    /* 4. Unmask EXTI13 and trigger on falling edge */
    EXTI->IMR  |=  (1UL << 13U);
    EXTI->FTSR |=  (1UL << 13U);
    EXTI->RTSR &= ~(1UL << 13U);
    EXTI->PR    =  (1UL << 13U);

    /* 5. Configure NVIC for EXTI15_10 */
    NVIC_SetPriority(EXTI15_10_IRQn, 2U);
    NVIC_EnableIRQ(EXTI15_10_IRQn);
}

void Button_RegisterCallback(Button_Callback_t cb) {
    g_button_callback = cb;
}

Button_State_t Button_ReadState(void) {
    /* PC13 is active-low on Nucleo-F411RE */
    return ((GPIOC->IDR & (1UL << 13U)) == 0U) ? BUTTON_PRESSED : BUTTON_RELEASED;
}

uint8_t Button_WasPressed(void) {
    if (g_button_pressed_flag) {
        g_button_pressed_flag = 0U;
        return 1U;
    }
    return 0U;
}

uint32_t Button_GetPressCount(void) {
    return g_button_press_count;
}

void EXTI15_10_IRQHandler(void) {
    if (EXTI->PR & (1UL << 13U)) {
        static uint32_t last_interrupt_time = 0U;
        uint32_t current_time = get_tick();

        if ((current_time - last_interrupt_time) >= BUTTON_DEBOUNCE_MS) {
            g_button_pressed_flag = 1U;
            g_button_press_count++;
            last_interrupt_time = current_time;
            if (g_button_callback != 0) {
                g_button_callback();
            }
        }
        /* Clear pending flag by writing 1 */
        EXTI->PR = (1UL << 13U);
    }
}
