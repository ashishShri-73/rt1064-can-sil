/*
 * main.c - i.MX RT1064 single-FlexCAN demo (GCC / Renode)
 *
 *  - LPUART1 @115200 8N1 is the console (EVK: OpenSDA virtual COM port)
 *  - FlexCAN2 @500 kbit/s (EVK: CAN connector J11, pins GPIO_AD_B0_14/15)
 *  - Every 500 ms a frame is transmitted (std ID 0x123, plus an extended
 *    ID 0x18FF1234 frame every 4th period)
 *  - Every received frame (any std/ext ID) is printed on the console
 *
 * Build options (make CAN_INSTANCE=1 LOOPBACK=1, or DEFS=-D...):
 *   APP_CAN_INSTANCE=1|2   FlexCAN instance (default 2)
 *   APP_CAN_LOOPBACK=1     internal loopback, frames are received by ourselves
 *   APP_CORE_CLOCK_HZ=...  core clock used for SysTick (default 600 MHz)
 */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "rt1064_regs.h"
#include "flexcan.h"

#ifndef APP_CAN_INSTANCE
#define APP_CAN_INSTANCE   2
#endif
#ifndef APP_CAN_LOOPBACK
#define APP_CAN_LOOPBACK   0
#endif
#ifndef APP_CORE_CLOCK_HZ
#define APP_CORE_CLOCK_HZ  600000000u
#endif
#define APP_CAN_BITRATE    500000u
#define APP_CAN_CLK_HZ     24000000u      /* CAN_CLK_ROOT = 24 MHz OSC */
#define APP_UART_CLK_HZ    24000000u      /* UART_CLK_ROOT = 24 MHz OSC */
#define APP_TX_PERIOD_MS   500u

#if APP_CAN_INSTANCE == 1
#define APP_CAN       FLEXCAN1
#define APP_CAN_IRQn  CAN1_IRQn
#define APP_CAN_NAME  "FLEXCAN1"
#else
#define APP_CAN       FLEXCAN2
#define APP_CAN_IRQn  CAN2_IRQn
#define APP_CAN_NAME  "FLEXCAN2"
#endif

/* ---------------------------------------------------------------------- */
/* SysTick millisecond tick                                                */
/* ---------------------------------------------------------------------- */
static volatile uint32_t s_ms;

void SysTick_Handler(void) { s_ms++; }

static void systick_init(void)
{
    SYST_RVR = (APP_CORE_CLOCK_HZ / 1000u) - 1u;
    SYST_CVR = 0u;
    SYST_CSR = 0x7u;                      /* CLKSOURCE=core, TICKINT, ENABLE */
}

/* ---------------------------------------------------------------------- */
/* Clocks + pins                                                           */
/* ---------------------------------------------------------------------- */
static void board_init_clocks(void)
{
    /* Gate FlexCAN clocks off while changing the root mux */
    CCM_CCGR0 &= ~((3u << 14) | (3u << 16) | (3u << 18) | (3u << 20));
    /* CAN_CLK_SEL = 01 (osc_clk 24 MHz), CAN_CLK_PODF = 0 (/1) */
    CCM_CSCMR2 = (CCM_CSCMR2 & ~((3u << 8) | (0x3Fu << 2))) | (1u << 8);
    /* FlexCAN1 (CG7, CG8) + FlexCAN2 (CG9, CG10) clocks on */
    CCM_CCGR0 |= (3u << 14) | (3u << 16) | (3u << 18) | (3u << 20);

    /* LPUART1: UART_CLK_SEL = 1 (osc 24 MHz), PODF = 0; clock gate CCGR5.CG12 */
    CCM_CCGR5 &= ~(3u << 24);
    CCM_CSCDR1 = (CCM_CSCDR1 & ~((1u << 6) | 0x3Fu)) | (1u << 6);
    CCM_CCGR5 |= (3u << 24);

    /* IOMUXC clock gate (CCGR4.CG1) is on after reset */
}

static void board_init_pins(void)
{
    /* LPUART1 TX/RX on GPIO_AD_B0_12/13, ALT2 */
    IOMUXC_MUX_AD_B0_12 = 2u;
    IOMUXC_MUX_AD_B0_13 = 2u;
    IOMUXC_PAD_AD_B0_12 = 0x10B0u;
    IOMUXC_PAD_AD_B0_13 = 0x10B0u;

#if APP_CAN_INSTANCE == 2
    /* FLEXCAN2 TX/RX on GPIO_AD_B0_14/15, ALT0 (EVK J11 via TJA1057 transceiver) */
    IOMUXC_MUX_AD_B0_14 = 0u;
    IOMUXC_MUX_AD_B0_15 = 0u;
    IOMUXC_FLEXCAN2_RX_SELECT_INPUT = 1u;   /* RX from GPIO_AD_B0_15 */
    IOMUXC_PAD_AD_B0_14 = 0x10B0u;
    IOMUXC_PAD_AD_B0_15 = 0x10B0u;
#else
    /* FLEXCAN1: add pin muxing for your board here (not wired on the EVK) */
#endif
}

/* ---------------------------------------------------------------------- */
/* LPUART1 console + printf retarget                                       */
/* ---------------------------------------------------------------------- */
static void uart_init(uint32_t clk_hz, uint32_t baud)
{
    const uint32_t osr = 13u;                 /* oversampling ratio 13 */
    uint32_t sbr = (clk_hz + (osr * baud) / 2u) / (osr * baud);

    LPUART1->GLOBAL = LPUART_GLOBAL_RST;
    LPUART1->GLOBAL = 0u;
    LPUART1->BAUD   = LPUART_BAUD_OSR(osr - 1u) | LPUART_BAUD_SBR(sbr);
    LPUART1->CTRL   = LPUART_CTRL_TE | LPUART_CTRL_RE;
}

static void uart_putc(char c)
{
    while ((LPUART1->STAT & LPUART_STAT_TDRE) == 0u) { }
    LPUART1->DATA = (uint8_t)c;
}

/* Console output used by printf() via _write() in syscalls.c */
void console_putc(int ch)
{
    if (ch == '\n') { uart_putc('\r'); }
    uart_putc((char)ch);
}

/* ---------------------------------------------------------------------- */
/* CAN                                                                      */
/* ---------------------------------------------------------------------- */
#if APP_CAN_INSTANCE == 1
void CAN1_IRQHandler(void) { flexcan_irq(FLEXCAN1); }
#else
void CAN2_IRQHandler(void) { flexcan_irq(FLEXCAN2); }
#endif

static void print_frame(const char *dir, const can_frame_t *f)
{
    printf("[%7lu ms] %s  %s ID=0x%0*lX  DLC=%u ",
           (unsigned long)s_ms, dir, f->ext ? "EXT" : "STD",
           f->ext ? 8 : 3, (unsigned long)f->id, (unsigned)f->dlc);
    if (f->rtr) {
        printf(" RTR");
    } else {
        printf(" DATA:");
        for (uint32_t i = 0; i < f->dlc; i++) { printf(" %02X", f->data[i]); }
    }
    printf("\n");
}

int main(void)
{
    board_init_clocks();
    board_init_pins();
    uart_init(APP_UART_CLK_HZ, 115200u);
    systick_init();
    enable_irq();

    printf("\n=== i.MX RT1064 FlexCAN demo ===\n");
    printf("%s, %lu kbit/s, loopback=%s\n", APP_CAN_NAME,
           (unsigned long)(APP_CAN_BITRATE / 1000u), APP_CAN_LOOPBACK ? "on" : "off");

    flexcan_config_t cfg = {
        .base     = APP_CAN,
        .irqn     = APP_CAN_IRQn,
        .clock_hz = APP_CAN_CLK_HZ,
        .bitrate  = APP_CAN_BITRATE,
        .loopback = APP_CAN_LOOPBACK != 0,
    };
    int rc = flexcan_init(&cfg);
    if (rc != 0) {
        printf("FlexCAN init failed (%d)\n", rc);
        for (;;) { }
    }
    printf("FlexCAN ready. CTRL1=0x%08lX MCR=0x%08lX\n",
           (unsigned long)APP_CAN->CTRL1, (unsigned long)APP_CAN->MCR);

    uint32_t counter = 0u;
    uint32_t next_tx = s_ms + APP_TX_PERIOD_MS;
    uint32_t last_dropped = 0u;

    for (;;) {
        can_frame_t rx;
        while (flexcan_rx_pop(&rx)) {
            print_frame("RX", &rx);
        }
        if (flexcan_rx_dropped() != last_dropped) {
            last_dropped = flexcan_rx_dropped();
            printf("warning: %lu RX frame(s) dropped/overrun\n", (unsigned long)last_dropped);
        }

        if ((int32_t)(s_ms - next_tx) >= 0) {
            next_tx += APP_TX_PERIOD_MS;

            can_frame_t tx = { .id = 0x123u, .ext = false, .dlc = 8u };
            tx.data[0] = (uint8_t)(counter >> 24); tx.data[1] = (uint8_t)(counter >> 16);
            tx.data[2] = (uint8_t)(counter >> 8);  tx.data[3] = (uint8_t)counter;
            tx.data[4] = 0xCAu; tx.data[5] = 0xFEu; tx.data[6] = 0xBAu; tx.data[7] = 0xBEu;

            bool ok = flexcan_send(APP_CAN, &tx, 2000000u);
            print_frame(ok ? "TX" : "TX-FAIL(no ACK)", &tx);

            if ((counter & 3u) == 3u) {
                can_frame_t tx2 = { .id = 0x18FF1234u, .ext = true, .dlc = 4u,
                                    .data = { 0x11, 0x22, 0x33, (uint8_t)counter } };
                ok = flexcan_send(APP_CAN, &tx2, 2000000u);
                print_frame(ok ? "TX" : "TX-FAIL(no ACK)", &tx2);
            }
            counter++;
        }
    }
}
