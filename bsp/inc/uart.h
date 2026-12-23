#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>

/**
 * @brief RX Ring Buffer size in bytes (usable capacity = UART_RX_BUFFER_SIZE - 1 = 127 bytes
 *        to distinguish full vs. empty states without locking between ISR and main loop).
 */
#define UART_RX_BUFFER_SIZE  128U

typedef struct {
    uint8_t buffer[UART_RX_BUFFER_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
    volatile uint32_t overflow_count;
} UART_RingBuffer_t;

void UART2_Init(uint32_t baudrate);
void UART2_WriteChar(char c);
void UART2_WriteString(const char *str);
char UART2_ReadChar(void);
void UART2_EnableRxInterrupt(void);
uint8_t UART2_RxBuffer_IsEmpty(void);
uint8_t UART2_RxBuffer_Read(uint8_t *byte);
uint32_t UART2_RxBuffer_GetOverflowCount(void);

#endif /* BSP_UART_H */
