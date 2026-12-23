#ifndef BSP_BUTTON_H
#define BSP_BUTTON_H

#include <stdint.h>

typedef enum {
    BUTTON_RELEASED = 0,
    BUTTON_PRESSED  = 1
} Button_State_t;

typedef void (*Button_Callback_t)(void);

void Button_Init(void);
void Button_RegisterCallback(Button_Callback_t cb);
Button_State_t Button_ReadState(void);
uint8_t Button_WasPressed(void);
uint32_t Button_GetPressCount(void);

#endif /* BSP_BUTTON_H */
