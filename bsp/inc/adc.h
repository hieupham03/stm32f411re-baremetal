#ifndef BSP_ADC_H
#define BSP_ADC_H

#include <stdint.h>

#define ADC_DMA_BUFFER_LEN  16U

/**
 * @brief Initialize ADC1 Channel 0 (PA0) in Continuous Mode with DMA2 Stream 0 Ch0.
 */
void ADC1_DMA_Init(void);

/**
 * @brief Return the latest raw 12-bit ADC sample (0..4095).
 */
uint16_t ADC1_DMA_GetLatest(void);

/**
 * @brief Return moving average across the circular DMA buffer (0..4095).
 */
uint16_t ADC1_DMA_GetAverage(void);

/**
 * @brief Convert raw 12-bit ADC reading to millivolts (assuming VDDA = 3300 mV).
 */
uint32_t ADC1_ToMillivolts(uint16_t raw);

#endif /* BSP_ADC_H */
