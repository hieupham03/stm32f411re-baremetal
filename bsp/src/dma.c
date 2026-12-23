#include "dma.h"
#include "stm32f411xe.h"

/* Circular RX DMA buffer (filled continuously by DMA1 Stream 5 with zero CPU IRQ) */
static volatile uint8_t  s_uart2_rx_dma_buf[DMA_UART2_RX_BUF_SIZE];
static volatile uint16_t s_uart2_rx_read_pos = 0U;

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

    /* 4. Peripheral address = USART2->DR */
    DMA1_Stream6->PAR = (uint32_t)&(USART2->DR);

    /* 5. Configure Stream 6: Channel 4, Mem->Periph, MINC=1, 8-bit, High priority */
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

    /* Ensure stream is disabled before reconfiguring */
    DMA1_Stream6->CR &= ~DMA_SxCR_EN;
    while (DMA1_Stream6->CR & DMA_SxCR_EN) {
    }

    /* Clear previous transfer flags */
    DMA1->HIFCR = DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6 |
                  DMA_HIFCR_CTEIF6 | DMA_HIFCR_CDMEIF6 | DMA_HIFCR_CFEIF6;

    /* Set memory source address and byte count */
    DMA1_Stream6->M0AR = (uint32_t)data;
    DMA1_Stream6->NDTR = length;

    /* Clear USART2 TC flag before starting DMA transfer */
    USART2->SR &= ~USART_SR_TC;

    /* Start DMA transfer */
    DMA1_Stream6->CR |= DMA_SxCR_EN;
}

bool DMA1_USART2_TxIsIdle(void) {
    /* Hardware automatically clears EN when NDTR reaches 0 in Normal mode */
    return (DMA1_Stream6->CR & DMA_SxCR_EN) == 0U;
}

void DMA1_USART2_RxCircularInit(void) {
    /* 1. Enable DMA1 clock */
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;

    /* 2. Disable USART2 RXNE interrupt so DMA owns RX exclusively */
    USART2->CR1 &= ~USART_CR1_RXNEIE;
    NVIC_DisableIRQ(USART2_IRQn);

    /* 3. Disable Stream 5 and wait until EN clears */
    DMA1_Stream5->CR &= ~DMA_SxCR_EN;
    while (DMA1_Stream5->CR & DMA_SxCR_EN) {
    }

    /* 4. Clear all Stream 5 interrupt flags */
    DMA1->HIFCR = DMA_HIFCR_CTCIF5 | DMA_HIFCR_CHTIF5 |
                  DMA_HIFCR_CTEIF5 | DMA_HIFCR_CDMEIF5 | DMA_HIFCR_CFEIF5;

    /* 5. Configure peripheral, memory, and circular buffer length */
    DMA1_Stream5->PAR  = (uint32_t)&(USART2->DR);
    DMA1_Stream5->M0AR = (uint32_t)s_uart2_rx_dma_buf;
    DMA1_Stream5->NDTR = DMA_UART2_RX_BUF_SIZE;

    /* 6. Channel 4 (USART2_RX), Periph->Mem (DIR=00), Circular, MINC=1, 8-bit */
    DMA1_Stream5->CR = (4UL << DMA_SxCR_CHSEL_Pos) |
                       DMA_SxCR_CIRC               |
                       DMA_SxCR_MINC               |
                       (2UL << DMA_SxCR_PL_Pos);

    s_uart2_rx_read_pos = 0U;

    /* 7. Enable USART2 DMA Receiver and start Stream 5 */
    USART2->CR3 |= USART_CR3_DMAR;
    DMA1_Stream5->CR |= DMA_SxCR_EN;
}

static uint16_t dma_uart2_rx_write_pos(void) {
    uint16_t remaining = (uint16_t)DMA1_Stream5->NDTR;
    return (uint16_t)((DMA_UART2_RX_BUF_SIZE - remaining) % DMA_UART2_RX_BUF_SIZE);
}

uint16_t DMA1_USART2_RxAvailable(void) {
    uint16_t write_pos = dma_uart2_rx_write_pos();
    uint16_t read_pos  = s_uart2_rx_read_pos;

    if (write_pos >= read_pos) {
        return (uint16_t)(write_pos - read_pos);
    }
    return (uint16_t)(DMA_UART2_RX_BUF_SIZE - read_pos + write_pos);
}

uint8_t DMA1_USART2_RxReadByte(uint8_t *out_byte) {
    if (out_byte == 0) {
        return 0U;
    }

    uint16_t write_pos = dma_uart2_rx_write_pos();
    if (s_uart2_rx_read_pos == write_pos) {
        return 0U;
    }

    *out_byte = s_uart2_rx_dma_buf[s_uart2_rx_read_pos];
    s_uart2_rx_read_pos = (uint16_t)((s_uart2_rx_read_pos + 1U) % DMA_UART2_RX_BUF_SIZE);
    return 1U;
}
