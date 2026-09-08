
#ifndef BSP_DMA_H_
#define BSP_DMA_H_

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Khởi tạo DMA1 Stream 6 cho USART2 TX
 */
void dma1_usart2_tx_init(void);

/**
 * @brief Bắt đầu truyền dữ liệu qua DMA (Non-blocking)
 * @param data 
 * @param length 
 */
void dma1_usart2_tx_start(const uint8_t *data, uint16_t length);

/**
 * @brief Kiểm tra xem DMA đã truyền xong gói tin chưa
 * @return true nếu đã truyền xong hoặc đang rảnh, false nếu đang bận truyền
 */
bool dma1_usart2_tx_is_completed(void);

#endif /* BSP_DMA_H_ */
