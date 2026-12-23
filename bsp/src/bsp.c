#include "bsp.h"

void BSP_Init(void) {
    SysTick_Init(100000000UL); /* 100 MHz SYSCLK -> 1 ms tick */
    GPIO_InitLED();
    Button_Init();
    UART2_Init(115200UL);
    UART2_EnableRxInterrupt();
    DMA1_USART2_TxInit();
}
