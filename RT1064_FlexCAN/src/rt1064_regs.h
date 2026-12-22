/*
 * rt1064_regs.h - minimal register definitions for i.MX RT1064 (Cortex-M7)
 *
 * Self-contained so the project builds without the MCUXpresso SDK.
 * Only the peripherals used by this demo are described.
 * Addresses / offsets: i.MX RT1064 Reference Manual (IMXRT1064RM).
 */
#ifndef RT1064_REGS_H
#define RT1064_REGS_H

#include <stdint.h>

#define REG32(addr)  (*(volatile uint32_t *)(addr))

/* ------------------------------------------------------------------ */
/* Cortex-M7 core                                                     */
/* ------------------------------------------------------------------ */
#define SCB_VTOR         REG32(0xE000ED08u)
#define SCB_CPACR        REG32(0xE000ED88u)

#define SYST_CSR         REG32(0xE000E010u)
#define SYST_RVR         REG32(0xE000E014u)
#define SYST_CVR         REG32(0xE000E018u)

#define NVIC_ISER(n)     REG32(0xE000E100u + 4u * (n))
#define NVIC_ICPR(n)     REG32(0xE000E280u + 4u * (n))
#define NVIC_IPR8(n)     (*(volatile uint8_t *)(0xE000E400u + (n)))

static inline void nvic_enable_irq(uint32_t irq)
{
    NVIC_ICPR(irq >> 5) = 1u << (irq & 31u);
    NVIC_ISER(irq >> 5) = 1u << (irq & 31u);
}
static inline void nvic_set_priority(uint32_t irq, uint8_t prio)
{
    NVIC_IPR8(irq) = (uint8_t)(prio << 4);   /* 4 priority bits on RT1064 */
}

#define enable_irq()   __asm volatile ("cpsie i" ::: "memory")
#define disable_irq()  __asm volatile ("cpsid i" ::: "memory")
#define dsb()          __asm volatile ("dsb sy" ::: "memory")
#define isb()          __asm volatile ("isb sy" ::: "memory")

/* IRQ numbers (RT1064) */
#define LPUART1_IRQn     20u
#define CAN1_IRQn        36u
#define CAN2_IRQn        37u

/* ------------------------------------------------------------------ */
/* CCM - clock control                                                */
/* ------------------------------------------------------------------ */
#define CCM_BASE         0x400FC000u
#define CCM_CSCMR2       REG32(CCM_BASE + 0x20u)   /* CAN_CLK_SEL[9:8], CAN_CLK_PODF[7:2] */
#define CCM_CSCDR1       REG32(CCM_BASE + 0x24u)   /* UART_CLK_SEL[6],  UART_CLK_PODF[5:0] */
#define CCM_CCGR0        REG32(CCM_BASE + 0x68u)
#define CCM_CCGR5        REG32(CCM_BASE + 0x7Cu)

/* ------------------------------------------------------------------ */
/* Watchdogs                                                          */
/* ------------------------------------------------------------------ */
#define WDOG1_WCR        (*(volatile uint16_t *)0x400B8000u)
#define WDOG2_WCR        (*(volatile uint16_t *)0x400D0000u)
#define RTWDOG_CS        REG32(0x400BC000u)
#define RTWDOG_CNT       REG32(0x400BC004u)
#define RTWDOG_TOVAL     REG32(0x400BC008u)

/* ------------------------------------------------------------------ */
/* IOMUXC - pin muxing                                                */
/* ------------------------------------------------------------------ */
#define IOMUXC_BASE      0x401F8000u
/* GPIO_AD_B0_12/13 -> LPUART1 TX/RX (ALT2)  - EVK debug UART (OpenSDA VCOM) */
#define IOMUXC_MUX_AD_B0_12   REG32(IOMUXC_BASE + 0x0ECu)
#define IOMUXC_MUX_AD_B0_13   REG32(IOMUXC_BASE + 0x0F0u)
#define IOMUXC_PAD_AD_B0_12   REG32(IOMUXC_BASE + 0x2DCu)
#define IOMUXC_PAD_AD_B0_13   REG32(IOMUXC_BASE + 0x2E0u)
/* GPIO_AD_B0_14/15 -> FLEXCAN2 TX/RX (ALT0) - EVK CAN connector J11 */
#define IOMUXC_MUX_AD_B0_14   REG32(IOMUXC_BASE + 0x0F4u)
#define IOMUXC_MUX_AD_B0_15   REG32(IOMUXC_BASE + 0x0F8u)
#define IOMUXC_PAD_AD_B0_14   REG32(IOMUXC_BASE + 0x2E4u)
#define IOMUXC_PAD_AD_B0_15   REG32(IOMUXC_BASE + 0x2E8u)
#define IOMUXC_FLEXCAN2_RX_SELECT_INPUT REG32(IOMUXC_BASE + 0x450u)

/* ------------------------------------------------------------------ */
/* LPUART                                                             */
/* ------------------------------------------------------------------ */
typedef struct {
    volatile uint32_t VERID, PARAM, GLOBAL, PINCFG, BAUD, STAT, CTRL, DATA,
                      MATCH, MODIR, FIFO, WATER;
} LPUART_Type;

#define LPUART1          ((LPUART_Type *)0x40184000u)

#define LPUART_BAUD_SBR(x)      ((uint32_t)(x) & 0x1FFFu)
#define LPUART_BAUD_OSR(x)      (((uint32_t)(x) & 0x1Fu) << 24)
#define LPUART_STAT_TDRE        (1u << 23)
#define LPUART_STAT_TC          (1u << 22)
#define LPUART_CTRL_TE          (1u << 19)
#define LPUART_CTRL_RE          (1u << 18)
#define LPUART_GLOBAL_RST       (1u << 1)

/* ------------------------------------------------------------------ */
/* FlexCAN (classic CAN 2.0B, FLEXCAN1/2 on RT1064 - 64 message buffers) */
/* ------------------------------------------------------------------ */
typedef struct {
    volatile uint32_t CS;
    volatile uint32_t ID;
    volatile uint32_t WORD0;   /* data bytes 0..3, byte 0 in bits 31:24 */
    volatile uint32_t WORD1;   /* data bytes 4..7, byte 4 in bits 31:24 */
} FLEXCAN_MB_Type;

typedef struct {
    volatile uint32_t MCR;          /* 0x000 */
    volatile uint32_t CTRL1;        /* 0x004 */
    volatile uint32_t TIMER;        /* 0x008 */
    uint32_t          _r0;          /* 0x00C */
    volatile uint32_t RXMGMASK;     /* 0x010 */
    volatile uint32_t RX14MASK;     /* 0x014 */
    volatile uint32_t RX15MASK;     /* 0x018 */
    volatile uint32_t ECR;          /* 0x01C */
    volatile uint32_t ESR1;         /* 0x020 */
    volatile uint32_t IMASK2;       /* 0x024 */
    volatile uint32_t IMASK1;       /* 0x028 */
    volatile uint32_t IFLAG2;       /* 0x02C */
    volatile uint32_t IFLAG1;       /* 0x030 */
    volatile uint32_t CTRL2;        /* 0x034 */
    volatile uint32_t ESR2;         /* 0x038 */
    uint32_t          _r1[2];       /* 0x03C */
    volatile uint32_t CRCR;         /* 0x044 */
    volatile uint32_t RXFGMASK;     /* 0x048 */
    volatile uint32_t RXFIR;        /* 0x04C */
    uint32_t          _r2[12];      /* 0x050 */
    FLEXCAN_MB_Type   MB[64];       /* 0x080 */
    uint32_t          _r3[256];     /* 0x480 */
    volatile uint32_t RXIMR[64];    /* 0x880 */
} FLEXCAN_Type;

#define FLEXCAN1         ((FLEXCAN_Type *)0x401D0000u)
#define FLEXCAN2         ((FLEXCAN_Type *)0x401D4000u)

/* MCR */
#define CAN_MCR_MDIS     (1u << 31)
#define CAN_MCR_FRZ      (1u << 30)
#define CAN_MCR_HALT     (1u << 28)
#define CAN_MCR_NOTRDY   (1u << 27)
#define CAN_MCR_SOFTRST  (1u << 25)
#define CAN_MCR_FRZACK   (1u << 24)
#define CAN_MCR_SUPV     (1u << 23)
#define CAN_MCR_WRNEN    (1u << 21)
#define CAN_MCR_LPMACK   (1u << 20)
#define CAN_MCR_SRXDIS   (1u << 17)
#define CAN_MCR_IRMQ     (1u << 16)
#define CAN_MCR_AEN      (1u << 12)
#define CAN_MCR_MAXMB(x) ((uint32_t)(x) & 0x7Fu)

/* CTRL1 */
#define CAN_CTRL1_PRESDIV(x) (((uint32_t)(x) & 0xFFu) << 24)
#define CAN_CTRL1_RJW(x)     (((uint32_t)(x) & 0x3u)  << 22)
#define CAN_CTRL1_PSEG1(x)   (((uint32_t)(x) & 0x7u)  << 19)
#define CAN_CTRL1_PSEG2(x)   (((uint32_t)(x) & 0x7u)  << 16)
#define CAN_CTRL1_CLKSRC     (1u << 13)
#define CAN_CTRL1_LPB        (1u << 12)
#define CAN_CTRL1_PROPSEG(x) ((uint32_t)(x) & 0x7u)

/* Message buffer CS word */
#define CAN_CS_CODE(x)       (((uint32_t)(x) & 0xFu) << 24)
#define CAN_CS_CODE_GET(cs)  (((cs) >> 24) & 0xFu)
#define CAN_CS_SRR           (1u << 22)
#define CAN_CS_IDE           (1u << 21)
#define CAN_CS_RTR           (1u << 20)
#define CAN_CS_DLC(x)        (((uint32_t)(x) & 0xFu) << 16)
#define CAN_CS_DLC_GET(cs)   (((cs) >> 16) & 0xFu)

#define CAN_ID_STD(id)       (((uint32_t)(id) & 0x7FFu) << 18)
#define CAN_ID_EXT(id)       ((uint32_t)(id) & 0x1FFFFFFFu)

/* RX codes */
#define MB_RX_INACTIVE   0x0u
#define MB_RX_FULL       0x2u
#define MB_RX_EMPTY      0x4u
#define MB_RX_OVERRUN    0x6u
/* TX codes */
#define MB_TX_INACTIVE   0x8u
#define MB_TX_ABORT      0x9u
#define MB_TX_DATA       0xCu

#endif /* RT1064_REGS_H */
