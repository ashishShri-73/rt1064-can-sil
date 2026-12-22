/*
 * flexcan.h - tiny register-level FlexCAN driver (classic CAN, mailbox mode)
 */
#ifndef FLEXCAN_H
#define FLEXCAN_H

#include <stdint.h>
#include <stdbool.h>
#include "rt1064_regs.h"

typedef struct {
    uint32_t id;        /* 11-bit or 29-bit identifier */
    bool     ext;       /* true = 29-bit extended frame */
    bool     rtr;       /* remote frame */
    uint8_t  dlc;       /* 0..8 */
    uint8_t  data[8];
    uint16_t timestamp; /* FlexCAN free-running timer at reception */
} can_frame_t;

typedef struct {
    FLEXCAN_Type *base;
    uint32_t      irqn;
    uint32_t      clock_hz;   /* CAN engine clock (CAN_CLK_ROOT) */
    uint32_t      bitrate;    /* e.g. 500000 */
    bool          loopback;   /* internal loopback (CTRL1.LPB) */
} flexcan_config_t;

/* Mailbox allocation */
#define CAN_RX_MB_STD0   0u   /* MB0, MB1 : receive any standard ID */
#define CAN_RX_MB_STD1   1u
#define CAN_RX_MB_EXT0   2u   /* MB2, MB3 : receive any extended ID */
#define CAN_RX_MB_EXT1   3u
#define CAN_TX_MB        8u   /* MB8      : transmit */
#define CAN_NUM_MB       16u  /* MAXMB = 15 */
#define CAN_RX_MB_MASK   0x0Fu

int  flexcan_init(const flexcan_config_t *cfg);
bool flexcan_send(FLEXCAN_Type *base, const can_frame_t *f, uint32_t timeout_loops);
/* Called from the IRQ handler: drains all full RX mailboxes into the RX queue */
void flexcan_irq(FLEXCAN_Type *base);
/* Main-loop side: pop one received frame (returns false if queue empty) */
bool flexcan_rx_pop(can_frame_t *out);
uint32_t flexcan_rx_dropped(void);

#endif
