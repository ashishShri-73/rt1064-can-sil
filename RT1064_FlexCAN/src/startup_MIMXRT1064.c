/*
 * startup_MIMXRT1064.c - C startup + vector table for i.MX RT1064 (Cortex-M7)
 *
 * Toolchain: arm-none-eabi-gcc, linker script MIMXRT1064_ram.ld
 * Image layout (RAM image): code in ITCM @0x00000000, data/stack in DTCM @0x20000000.
 */
#include <stdint.h>
#include "rt1064_regs.h"

extern int  main(void);
void SystemInit(void);

/* ---- Symbols from the linker script ----------------------------- */
extern uint32_t __StackTop;
extern uint32_t __data_load__, __data_start__, __data_end__;
extern uint32_t __bss_start__, __bss_end__;
#define STACK_TOP  ((void *)&__StackTop)

/* ---- Handlers ------------------------------------------------------ */
void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_ALIAS __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void)        WEAK_ALIAS;
void HardFault_Handler(void)  WEAK_ALIAS;
void MemManage_Handler(void)  WEAK_ALIAS;
void BusFault_Handler(void)   WEAK_ALIAS;
void UsageFault_Handler(void) WEAK_ALIAS;
void SVC_Handler(void)        WEAK_ALIAS;
void DebugMon_Handler(void)   WEAK_ALIAS;
void PendSV_Handler(void)     WEAK_ALIAS;
void SysTick_Handler(void)    WEAK_ALIAS;
void CAN1_IRQHandler(void)    WEAK_ALIAS;
void CAN2_IRQHandler(void)    WEAK_ALIAS;
void LPUART1_IRQHandler(void) WEAK_ALIAS;

#define NUM_IRQS 160u

/* Vector table: 16 core exceptions + 160 device IRQs.
 * A range designator fills all IRQs with Default_Handler, later entries override it. */
#pragma GCC diagnostic ignored "-Woverride-init"
__attribute__((section(".isr_vector"), used))
const void * const __Vectors[16 + NUM_IRQS] = {
    STACK_TOP,
    (void *)Reset_Handler,
    (void *)NMI_Handler,
    (void *)HardFault_Handler,
    (void *)MemManage_Handler,
    (void *)BusFault_Handler,
    (void *)UsageFault_Handler,
    0, 0, 0, 0,
    (void *)SVC_Handler,
    (void *)DebugMon_Handler,
    0,
    (void *)PendSV_Handler,
    (void *)SysTick_Handler,

    /* Device IRQs - only the ones this demo uses are named, the rest default */
    [16 + 0 ... 16 + NUM_IRQS - 1] = (void *)Default_Handler,
    [16 + LPUART1_IRQn]            = (void *)LPUART1_IRQHandler,
    [16 + CAN1_IRQn]               = (void *)CAN1_IRQHandler,
    [16 + CAN2_IRQn]               = (void *)CAN2_IRQHandler,
};

void Reset_Handler(void)
{
    SystemInit();

    uint32_t *src = &__data_load__;
    uint32_t *dst = &__data_start__;
    while (dst < &__data_end__) { *dst++ = *src++; }
    for (dst = &__bss_start__; dst < &__bss_end__; ) { *dst++ = 0u; }
    (void)main();
    for (;;) { }
}

void Default_Handler(void)
{
    for (;;) { }
}

/* ---- SystemInit ----------------------------------------------------- */
void SystemInit(void)
{
    /* Enable FPU (CP10/CP11 full access) */
    SCB_CPACR |= (0xFu << 20);
    dsb(); isb();

    /* Vector table lives at the start of the image (ITCM, 0x00000000) */
    SCB_VTOR = (uint32_t)(uintptr_t)__Vectors;

    /* Disable WDOG1 / WDOG2 (WDE bit 2) */
    if (WDOG1_WCR & (1u << 2)) { WDOG1_WCR &= (uint16_t)~(1u << 2); }
    if (WDOG2_WCR & (1u << 2)) { WDOG2_WCR &= (uint16_t)~(1u << 2); }

    /* Disable RTWDOG (enabled out of reset on RT10xx) */
    RTWDOG_CNT   = 0xD928C520u;         /* unlock key */
    RTWDOG_TOVAL = 0xFFFFu;
    RTWDOG_CS    = (RTWDOG_CS & ~(1u << 7)) | (1u << 5);  /* EN=0, UPDATE=1 */
}
