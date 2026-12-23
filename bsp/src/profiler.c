#include "profiler.h"
#include "stm32f4xx.h"

#define PROFILER_CPU_MHZ    100UL

void Profiler_Init(void) {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t Profiler_GetCycles(void) {
    return DWT->CYCCNT;
}

uint32_t Profiler_CyclesToUs(uint32_t cycles) {
    return cycles / PROFILER_CPU_MHZ;
}

uint32_t Profiler_CalcLoadPercent(uint32_t busy_cycles, uint32_t total_cycles) {
    if (total_cycles == 0U) {
        return 0U;
    }
    uint64_t pct = ((uint64_t)busy_cycles * 100ULL) / (uint64_t)total_cycles;
    return (pct > 100ULL) ? 100U : (uint32_t)pct;
}
