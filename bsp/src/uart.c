#include "stm32f4xx.h"
#include "uart.h"
#include <stddef.h>
// Instance tĩnh của Ring Buffer lưu dữ liệu nhận được trong ISR
static volatile UART_RingBuffer_t rx_ring_buffer = {
    .buffer = {0},
    .head = 0,
    .tail = 0,
    .overflow_count = 0
};

void UART2_Init(uint32_t baudrate) {
    /*Bật Clock cho ngoại vi GPIOA và USART2 */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    /*Cấu hình chân GPIO PA2 (TX) và PA3 (RX)*/
    // Xoá và set MODER thành 10 (Alternate Function) cho PA2, PA3
    GPIOA->MODER &= ~((3UL << (2 * 2)) | (3UL << (3 * 2)));
    GPIOA->MODER |= ((2UL << (2 * 2)) | (2UL << (3 * 2)));

    // Set OSPEEDR thành 11 (Very High Speed)
    GPIOA->OSPEEDR |= ((3UL << (2 * 2)) | (3UL << (3 * 2)));

    // Set PUPDR: PA3 (RX) Pull-up (01), PA2 không cần pull
    GPIOA->PUPDR &= ~((3UL << (2 * 2)) | (3UL << (3 * 2)));
    GPIOA->PUPDR |= (1UL << (3 * 2)); 

    // Cấu hình AF7 (0b0111) cho PA2 (bits 11:8) và PA3 (bits 15:12)
    GPIOA->AFR[0] &= ~((0xFUL << (2 * 4)) | (0xFUL << (3 * 4)));
    GPIOA->AFR[0] |= ((7UL << (2 * 4)) | (7UL << (3 * 4)));

    /* Cấu hình Baudrate (Thanh ghi USART2->BRR)  
     * - PCLK1 = 50,000,000 Hz (APB1 clock khi SYSCLK = 100 MHz)        *
     * - Tự động làm tròn: BRR = (PCLK1 + (baudrate / 2)) / baudrate    *
*/
    uint32_t pclk1 = 50000000UL;
    USART2->BRR = (pclk1 + (baudrate / 2U)) / baudrate;

    /* Cấu hình Control Register 1 (USART2->CR1)                *
     * - Transmitter Enable (TE)                                        *
     * - Receiver Enable (RE)                                          *
     * - 8 Data bits (M = 0), Không Parity (PCE = 0)                   *
     * - Bật ngoại vi USART (UE)                                        *
*/
    USART2->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

void UART2_WriteChar(char c) {
    // 1. Đợi cho đến khi cờ TXE (Transmit data register empty) bằng 1
    while (!(USART2->SR & USART_SR_TXE));

    // 2. Ghi ký tự c vào thanh ghi dữ liệu USART2->DR
    USART2->DR = ((uint32_t)c & 0xFFU);
}

void UART2_WriteString(const char *str) {
    if (str == NULL) {
        return;
    }
    while (*str != '\0') {
        UART2_WriteChar(*str++);
    }
}

char UART2_ReadChar(void) {
    // 1. Đợi cho đến khi cờ RXNE (Read data register not empty) bằng 1
    while (!(USART2->SR & USART_SR_RXNE));

    // 2. Đọc và trả về dữ liệu từ thanh ghi USART2->DR
    return (char)(USART2->DR & 0xFFU);
}

void UART2_EnableRxInterrupt(void) {
    /* 
     * Bật ngắt nhận trên USART2 (RXNEIE)                     */
    USART2->CR1 |= USART_CR1_RXNEIE;

    /* 
     * Cấu hình NVIC                 
    */
    NVIC_SetPriority(USART2_IRQn, 1);
    NVIC_EnableIRQ(USART2_IRQn);
}

uint8_t UART2_RxBuffer_IsEmpty(void) {
    return (rx_ring_buffer.head == rx_ring_buffer.tail) ? 1U : 0U;
}

uint8_t UART2_RxBuffer_Read(uint8_t *byte) {
    if (UART2_RxBuffer_IsEmpty()) {
        return 0;
    }

    *byte = rx_ring_buffer.buffer[rx_ring_buffer.head];
    rx_ring_buffer.head = (rx_ring_buffer.head + 1U) % UART_RX_BUFFER_SIZE;
    return 1;
}

uint32_t UART2_RxBuffer_GetOverflowCount(void) {
    return rx_ring_buffer.overflow_count;
}

/**
 * @brief Trình phục vụ ngắt USART2 (USART2 Interrupt Service Routine)
 */
void USART2_IRQHandler(void) {
    uint32_t sr = USART2->SR;

    /* Handle Overrun Error (ORE): reading SR then DR clears ORE */
    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t data = (uint8_t)(USART2->DR & 0xFFU);
        if (sr & USART_SR_RXNE) {
            uint16_t next_tail = (uint16_t)((rx_ring_buffer.tail + 1U) % UART_RX_BUFFER_SIZE);

            if (next_tail != rx_ring_buffer.head) {
                rx_ring_buffer.buffer[rx_ring_buffer.tail] = data;
                rx_ring_buffer.tail = next_tail;
            } else {
                rx_ring_buffer.overflow_count++;
            }
        }
    }
}

