#ifndef BSP_DMA_H
#define BSP_DMA_H

#include <stdint.h>
#include <stdbool.h>

#define DMA_UART2_RX_BUF_SIZE   256U

/* --- USART2 TX DMA (DMA1 Stream 6, Channel 4) --- */
void DMA1_USART2_TxInit(void);
void DMA1_USART2_TxStart(const uint8_t *data, uint16_t length);
bool DMA1_USART2_TxIsIdle(void);

/* --- USART2 RX Circular DMA (DMA1 Stream 5, Channel 4) --- */
void DMA1_USART2_RxCircularInit(void);
uint16_t DMA1_USART2_RxAvailable(void);
uint8_t DMA1_USART2_RxReadByte(uint8_t *out_byte);

#endif /* BSP_DMA_H */
