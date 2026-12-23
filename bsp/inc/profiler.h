#ifndef BSP_PROFILER_H
#define BSP_PROFILER_H

#include <stdint.h>

/**
 * @brief Enable Cortex-M4 DWT Cycle Counter (CYCCNT) for high-resolution CPU profiling.
 */
void Profiler_Init(void);

/**
 * @brief Read current 32-bit CPU cycle count (10 ns resolution at 100 MHz).
 */
uint32_t Profiler_GetCycles(void);

/**
 * @brief Convert elapsed CPU cycles to microseconds (at 100 MHz SYSCLK).
 */
uint32_t Profiler_CyclesToUs(uint32_t cycles);

/**
 * @brief Compute CPU load percentage (0..100) from busy cycles over window cycles.
 */
uint32_t Profiler_CalcLoadPercent(uint32_t busy_cycles, uint32_t total_cycles);

#endif /* BSP_PROFILER_H */
