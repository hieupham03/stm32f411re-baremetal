#include "bsp.h"

void BSP_Init(void) {
    Fault_Init();
    Profiler_Init();
    SysTick_Init(100000000UL);
    GPIO_InitLED();
    Button_Init();
    UART2_Init(115200UL);
    DMA1_USART2_TxInit();
    DMA1_USART2_RxCircularInit();
    ADC1_DMA_Init();
    TIM2_Init_1ms();
    TIM1_PWM_Init(1000UL);
    I2C1_Init(I2C_SPEED_400KHZ);
}
