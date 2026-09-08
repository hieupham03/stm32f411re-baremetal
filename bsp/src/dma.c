#include "dma.h"
#include "stm32f411xe.h"

void dma1_usart2_tx_init(void) {
    /* 1. Bật Clock cho bộ điều khiển DMA1 */
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;

    /* 2. Vô hiệu hóa Stream 6 để cấu hình */
    DMA1_Stream6->CR &= ~DMA_SxCR_EN;
    while (DMA1_Stream6->CR & DMA_SxCR_EN) {
        /* Chờ cho đến khi Stream thực sự tắt */
    }

    /* 3. Xóa các cờ trạng thái cũ của Stream 6 trong HIFCR */
    DMA1->HIFCR |= DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6 | 
                   DMA_HIFCR_CTEIF6 | DMA_HIFCR_CDMEIF6 | DMA_HIFCR_CFEIF6;

    /* 4. Cài đặt địa chỉ thanh ghi ngoại vi */
    DMA1_Stream6->PAR = (uint32_t)&(USART2->DR);

    /* 5. Cấu hình thanh ghi DMA_SxCR:
     * - CHSEL[2:0] = 4 (Channel 4 cho USART2_TX)
     * - DIR[1:0]   = 01 (Memory-to-Peripheral)
     * - MINC       = 1 (Tự tăng địa chỉ bộ nhớ Memory)
     * - PINC       = 0 (Địa chỉ ngoại vi cố định)
     * - PSIZE/MSIZE= 00 (Truyền từng byte 8-bit)
     * - PL[1:0]    = 10 (Độ ưu tiên cao - High Priority)
     */
    DMA1_Stream6->CR = (4U << DMA_SxCR_CHSEL_Pos) | /* Channel 4 */
                       (1U << DMA_SxCR_DIR_Pos)   | /* Memory-to-Peripheral */
                       DMA_SxCR_MINC              | /* Memory Increment */
                       (2U << DMA_SxCR_PL_Pos);     /* High Priority */

    /* 6. Cho phép USART2 phát tín hiệu DMA khi TXE trống */
    USART2->CR3 |= USART_CR3_DMAT;
}

void dma1_usart2_tx_start(const uint8_t *data, uint16_t length) {
    if (length == 0 || data == 0) return;

    /* Đảm bảo Stream đã dừng trước khi nạp lại */
    DMA1_Stream6->CR &= ~DMA_SxCR_EN;
    while (DMA1_Stream6->CR & DMA_SxCR_EN);

    /* Xóa cờ ngắt cũ của Stream 6 */
    DMA1->HIFCR |= DMA_HIFCR_CTCIF6 | DMA_HIFCR_CTEIF6;

    /* Cài đặt địa chỉ nguồn (RAM) và số lượng byte */
    DMA1_Stream6->M0AR = (uint32_t)data;
    DMA1_Stream6->NDTR = length;

    /* Xóa cờ TC của UART trước khi bắt đầu đợt truyền mới */
    USART2->SR &= ~USART_SR_TC;

    /* Kích hoạt Stream để DMA bắt đầu tự động bơm dữ liệu */
    DMA1_Stream6->CR |= DMA_SxCR_EN;
}

bool dma1_usart2_tx_is_completed(void) {
    /* Kiểm tra cờ TCIF6 trong thanh ghi HISR (Transfer Complete Stream 6) */
    return (DMA1->HISR & DMA_HISR_TCIF6) != 0;
}
