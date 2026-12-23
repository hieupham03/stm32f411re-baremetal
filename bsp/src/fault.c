#include "fault.h"
#include "stm32f4xx.h"

volatile FaultInfo_t g_fault_info = {0};

void Fault_Init(void) {
    /* Enable UsageFault, BusFault, and MemManage faults + trap divide-by-zero */
    SCB->SHCSR |= SCB_SHCSR_USGFAULTENA_Msk
               |  SCB_SHCSR_BUSFAULTENA_Msk
               |  SCB_SHCSR_MEMFAULTENA_Msk;
    SCB->CCR |= SCB_CCR_DIV_0_TRP_Msk;
}

void Fault_CaptureFrame(uint32_t *stack_frame) {
    g_fault_info.r0    = stack_frame[0];
    g_fault_info.r1    = stack_frame[1];
    g_fault_info.r2    = stack_frame[2];
    g_fault_info.r3    = stack_frame[3];
    g_fault_info.r12   = stack_frame[4];
    g_fault_info.lr    = stack_frame[5];
    g_fault_info.pc    = stack_frame[6];
    g_fault_info.psr   = stack_frame[7];

    g_fault_info.cfsr  = SCB->CFSR;
    g_fault_info.hfsr  = SCB->HFSR;
    g_fault_info.dfsr  = SCB->DFSR;
    g_fault_info.afsr  = SCB->AFSR;
    g_fault_info.mmfar = SCB->MMFAR;
    g_fault_info.bfar  = SCB->BFAR;
    g_fault_info.valid = 1U;

    /* Break into debugger if attached, then halt */
    __BKPT(0);
    while (1) {
    }
}

__attribute__((naked)) void HardFault_Handler(void) {
    __asm volatile (
        "tst lr, #4                \n"
        "ite eq                    \n"
        "mrseq r0, msp             \n"
        "mrsne r0, psp             \n"
        "b Fault_CaptureFrame      \n"
    );
}

void Fault_TriggerTest(void) {
    /* Trigger an imprecise/precise BusFault/HardFault via invalid memory write */
    volatile uint32_t *invalid_ptr = (volatile uint32_t *)0xCCCCCCCCUL;
    *invalid_ptr = 0xDEADBEEFUL;
}
