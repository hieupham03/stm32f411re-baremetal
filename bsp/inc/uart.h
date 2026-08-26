#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>

/**
 * @brief Định nghĩa kích thước bộ đệm vòng nhận (Ring Buffer RX)
 * Sử dụng bộ đệm vòng để tránh mất mát dữ liệu khi nhận ngắt từ PC.
 */
#define UART_RX_BUFFER_SIZE  128

/**
 * @brief Cấu trúc bộ đệm vòng (Ring Buffer) dùng để lưu dữ liệu nhận từ Interrupt
 */
typedef struct {
    uint8_t buffer[UART_RX_BUFFER_SIZE];
    volatile uint16_t head;
    volatile uint16_t tail;
} UART_RingBuffer_t;

/**
 * @brief Khởi tạo ngoại vi USART2 (PA2 = TX, PA3 = RX)
 * @param baudrate: Tốc độ baud mong muốn (ví dụ: 115200)
 * 
 * Hướng dẫn tự học:
 * - Kích hoạt clock cho GPIOA và USART2.
 * - Cấu hình chân PA2, PA3 sang chế độ AF (Alternate Function) và chọn AF7.
 * - Tính toán BRR dựa trên PCLK1 (50 MHz) và nạp vào thanh ghi USART2->BRR.
 * - Bật Transmitter (TE) và Receiver (RE) trong CR1.
 * - Bật USART2 (UE) trong CR1.
 */
void UART2_Init(uint32_t baudrate);

/**
 * @brief Truyền 1 ký tự qua UART (Chế độ Polling - Đợi cờ TXE)
 * @param c: Ký tự cần truyền
 */
void UART2_WriteChar(char c);

/**
 * @brief Truyền một chuỗi ký tự kết thúc bằng NULL qua UART
 * @param str: Con trỏ trỏ tới chuỗi ký tự cần truyền
 */
void UART2_WriteString(const char *str);

/**
 * @brief Nhận 1 ký tự qua UART (Chế độ Polling - Đợi cờ RXNE)
 * @return Ký tự nhận được
 * @note Hàm này sẽ chặn (block) CPU cho đến khi nhận được dữ liệu.
 */
char UART2_ReadChar(void);

/**
 * @brief Kích hoạt ngắt nhận (RXNE Interrupt) cho USART2 trên NVIC
 * 
 * Hướng dẫn tự học:
 * - Bật bit RXNEIE (RXNE Interrupt Enable) trong USART2->CR1.
 * - Cấu hình mức độ ưu tiên của USART2_IRQn trong NVIC.
 * - Enable vector ngắt USART2_IRQn trên NVIC.
 */
void UART2_EnableRxInterrupt(void);

/**
 * @brief Kiểm tra xem bộ đệm vòng nhận (Ring Buffer RX) có trống không
 * @return 1 nếu trống, 0 nếu có dữ liệu
 */
uint8_t UART2_RxBuffer_IsEmpty(void);

/**
 * @brief Đọc 1 byte dữ liệu từ bộ đệm vòng nhận (Ring Buffer RX)
 * @param[out] byte: Con trỏ lưu byte đọc được
 * @return 1 nếu đọc thành công, 0 nếu bộ đệm trống
 */
uint8_t UART2_RxBuffer_Read(uint8_t *byte);

#endif // BSP_UART_H
