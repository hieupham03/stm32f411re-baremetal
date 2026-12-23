#ifndef BSP_DMA_H
#define BSP_DMA_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Initialize DMA1 Stream 6 (Channel 4) for USART2 TX.
 */
void DMA1_USART2_TxInit(void);

/**
 * @brief Start non-blocking USART2 TX transfer via DMA1 Stream 6.
 */
void DMA1_USART2_TxStart(const uint8_t *data, uint16_t length);

/**
 * @brief Return true when DMA1 Stream 6 is idle and ready for a new transfer.
 */
bool DMA1_USART2_TxIsIdle(void);

#endif /* BSP_DMA_H */
