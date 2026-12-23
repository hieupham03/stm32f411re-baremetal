#include "dma.h"
#include "stm32f411xe.h"

void DMA1_USART2_TxInit(void) {
    /* 1. Enable DMA1 clock */
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;

    /* 2. Disable Stream 6 and wait until EN clears */
    DMA1_Stream6->CR &= ~DMA_SxCR_EN;
    while (DMA1_Stream6->CR & DMA_SxCR_EN) {
    }

    /* 3. Clear all Stream 6 interrupt flags (HIFCR is write-only) */
    DMA1->HIFCR = DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6 |
                  DMA_HIFCR_CTEIF6 | DMA_HIFCR_CDMEIF6 | DMA_HIFCR_CFEIF6;

    /* 4. Set peripheral register address (USART2->DR) */
    DMA1_Stream6->PAR = (uint32_t)&(USART2->DR);

    /* 5. Configure Stream 6: Channel 4 (USART2_TX), Mem->Periph, MINC=1, 8-bit, High priority */
    DMA1_Stream6->CR = (4UL << DMA_SxCR_CHSEL_Pos) |
                       (1UL << DMA_SxCR_DIR_Pos)   |
                       DMA_SxCR_MINC               |
                       (2UL << DMA_SxCR_PL_Pos);

    /* 6. Enable USART2 DMA Transmitter request */
    USART2->CR3 |= USART_CR3_DMAT;
}

void DMA1_USART2_TxStart(const uint8_t *data, uint16_t length) {
    if ((data == 0) || (length == 0U)) {
        return;
    }

    /* Ensure Stream 6 is disabled before reconfiguring */
    DMA1_Stream6->CR &= ~DMA_SxCR_EN;
    while (DMA1_Stream6->CR & DMA_SxCR_EN) {
    }

    /* Clear previous transfer flags */
    DMA1->HIFCR = DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6 |
                  DMA_HIFCR_CTEIF6 | DMA_HIFCR_CDMEIF6 | DMA_HIFCR_CFEIF6;

    /* Load source address and transfer length */
    DMA1_Stream6->M0AR = (uint32_t)data;
    DMA1_Stream6->NDTR = length;

    /* Clear USART2 TC flag before starting transfer */
    USART2->SR &= ~USART_SR_TC;

    /* Start DMA transfer */
    DMA1_Stream6->CR |= DMA_SxCR_EN;
}

bool DMA1_USART2_TxIsIdle(void) {
    /* Hardware automatically clears EN when NDTR reaches 0 in Normal mode */
    return (DMA1_Stream6->CR & DMA_SxCR_EN) == 0U;
}
