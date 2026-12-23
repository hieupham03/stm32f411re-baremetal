#include "adc.h"
#include "stm32f411xe.h"

static volatile uint16_t s_adc_dma_buf[ADC_DMA_BUFFER_LEN];

void ADC1_DMA_Init(void) {
    /* 1. Enable GPIOA, ADC1, and DMA2 clocks */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_DMA2EN;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    /* 2. Configure PA0 (ADC1_IN0) as Analog mode (MODER = 11), no pull */
    GPIOA->MODER |=  (3UL << (0U * 2U));
    GPIOA->PUPDR &= ~(3UL << (0U * 2U));

    /* 3. Configure DMA2 Stream 0 Channel 0 (ADC1) in Circular 16-bit mode */
    DMA2_Stream0->CR &= ~DMA_SxCR_EN;
    while (DMA2_Stream0->CR & DMA_SxCR_EN) {
    }

    DMA2->LIFCR = DMA_LIFCR_CTCIF0 | DMA_LIFCR_CHTIF0 |
                  DMA_LIFCR_CTEIF0 | DMA_LIFCR_CDMEIF0 | DMA_LIFCR_CFEIF0;

    DMA2_Stream0->PAR  = (uint32_t)&(ADC1->DR);
    DMA2_Stream0->M0AR = (uint32_t)s_adc_dma_buf;
    DMA2_Stream0->NDTR = ADC_DMA_BUFFER_LEN;

    /* CHSEL=0, PSIZE=16-bit (01), MSIZE=16-bit (01), MINC=1, CIRC=1, DIR=P2M (00) */
    DMA2_Stream0->CR = (0UL << DMA_SxCR_CHSEL_Pos) |
                       (1UL << DMA_SxCR_MSIZE_Pos) |
                       (1UL << DMA_SxCR_PSIZE_Pos) |
                       DMA_SxCR_MINC               |
                       DMA_SxCR_CIRC               |
                       (1UL << DMA_SxCR_PL_Pos);

    DMA2_Stream0->CR |= DMA_SxCR_EN;

    /* 4. ADC Common prescaler: APB2(100MHz) / 4 = 25 MHz (max 36 MHz) */
    ADC1_COMMON->CCR &= ~ADC_CCR_ADCPRE;
    ADC1_COMMON->CCR |=  ADC_CCR_ADCPRE_0;

    /* 5. Configure ADC1: 12-bit, single channel (IN0), 84 cycles sample time */
    ADC1->CR1   = 0U;
    ADC1->SMPR2 &= ~ADC_SMPR2_SMP0;
    ADC1->SMPR2 |=  (4UL << ADC_SMPR2_SMP0_Pos); /* 84 cycles */
    ADC1->SQR1  = 0U; /* 1 conversion in regular sequence */
    ADC1->SQR3  = 0U; /* Channel 0 */

    /* 6. Enable Continuous Conversion, DMA, DDS (continuous DMA requests), and ADON */
    ADC1->CR2 = ADC_CR2_CONT | ADC_CR2_DMA | ADC_CR2_DDS | ADC_CR2_ADON;

    /* 7. Start continuous conversion */
    ADC1->CR2 |= ADC_CR2_SWSTART;
}

uint16_t ADC1_DMA_GetLatest(void) {
    uint16_t remaining = (uint16_t)DMA2_Stream0->NDTR;
    uint16_t idx = (uint16_t)((ADC_DMA_BUFFER_LEN - remaining + ADC_DMA_BUFFER_LEN - 1U) % ADC_DMA_BUFFER_LEN);
    return s_adc_dma_buf[idx];
}

uint16_t ADC1_DMA_GetAverage(void) {
    uint32_t sum = 0U;
    for (uint32_t i = 0U; i < ADC_DMA_BUFFER_LEN; i++) {
        sum += s_adc_dma_buf[i];
    }
    return (uint16_t)(sum / ADC_DMA_BUFFER_LEN);
}

uint32_t ADC1_ToMillivolts(uint16_t raw) {
    return ((uint32_t)raw * 3300UL) / 4095UL;
}
