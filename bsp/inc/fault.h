#ifndef BSP_FAULT_H
#define BSP_FAULT_H

#include <stdint.h>

/**
 * @brief Snapshot of Cortex-M4 stacked exception frame and fault status registers.
 *        Inspect `g_fault_info` in GDB after a HardFault to locate the exact PC/LR.
 */
typedef struct {
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;
    uint32_t lr;
    uint32_t pc;
    uint32_t psr;
    uint32_t cfsr;
    uint32_t hfsr;
    uint32_t dfsr;
    uint32_t afsr;
    uint32_t mmfar;
    uint32_t bfar;
    uint8_t  valid;
} FaultInfo_t;

extern volatile FaultInfo_t g_fault_info;

/**
 * @brief Enable MemManage, BusFault, UsageFault, and Divide-by-Zero trapping.
 */
void Fault_Init(void);

/**
 * @brief Intentionally trigger a HardFault (NULL / invalid address access) for GDB lab.
 */
void Fault_TriggerTest(void);

#endif /* BSP_FAULT_H */
