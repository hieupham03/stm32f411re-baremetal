#include "bsp.h"
void BSP_Init(void) {

    SysTick_Init(100000000); // 100MHz system clock
    GPIO_InitLED();
    Button_Init();

    UART2_Init(115200);
    UART2_EnableRxInterrupt();

}
