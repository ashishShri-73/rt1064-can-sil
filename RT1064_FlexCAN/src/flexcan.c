/*
 * flexcan.c - tiny register-level FlexCAN driver for i.MX RT1064
 *
 * Classic CAN 2.0B, individual mailboxes (no RX FIFO):
 *   MB0..MB1  RX, standard IDs, accept-all mask
 *   MB2..MB3  RX, extended IDs, accept-all mask
 *   MB8       TX
 */
#include "flexcan.h"

/* ---- RX ring buffer (ISR -> main loop) ----------------------------- */
#define RXQ_LEN 32u
static volatile can_frame_t s_rxq[RXQ_LEN];
static volatile uint32_t    s_rx_head, s_rx_tail, s_rx_dropped;

static void rxq_push(const can_frame_t *f)
{
    uint32_t next = (s_rx_head + 1u) % RXQ_LEN;
    if (next == s_rx_tail) { s_rx_dropped++; return; }
    s_rxq[s_rx_head] = *f;
    s_rx_head = next;
}

bool flexcan_rx_pop(can_frame_t *out)
{
    if (s_rx_tail == s_rx_head) { return false; }
    *out = s_rxq[s_rx_tail];
    s_rx_tail = (s_rx_tail + 1u) % RXQ_LEN;
    return true;
}

uint32_t flexcan_rx_dropped(void) { return s_rx_dropped; }

/* ---- Helpers ---------------------------------------------------------- */
static bool wait_set(volatile uint32_t *reg, uint32_t mask, bool set)
{
    for (uint32_t i = 0; i < 1000000u; i++) {
        if (((*reg & mask) != 0u) == set) { return true; }
    }
    return false;
}

static void enter_freeze(FLEXCAN_Type *can)
{
    can->MCR |= CAN_MCR_FRZ | CAN_MCR_HALT;
    (void)wait_set(&can->MCR, CAN_MCR_FRZACK, true);
}

static void exit_freeze(FLEXCAN_Type *can)
{
    can->MCR &= ~(CAN_MCR_FRZ | CAN_MCR_HALT);
    (void)wait_set(&can->MCR, CAN_MCR_FRZACK, false);
    (void)wait_set(&can->MCR, CAN_MCR_NOTRDY, false);
}

/* Pick PRESDIV and segments: 1 + PROP + PSEG1 + PSEG2 = N time quanta, ~80% sample point */
static int calc_timing(uint32_t clk, uint32_t bitrate, uint32_t *ctrl1)
{
    for (uint32_t n = 25u; n >= 8u; n--) {
        uint32_t div = bitrate * n;
        if ((clk % div) != 0u) { continue; }
        uint32_t presdiv = clk / div;
        if (presdiv == 0u || presdiv > 256u) { continue; }

        uint32_t pseg2 = (n + 2u) / 5u;           /* ~20 % */
        if (pseg2 < 2u) { pseg2 = 2u; }
        if (pseg2 > 8u) { pseg2 = 8u; }
        uint32_t rest  = n - 1u - pseg2;
        uint32_t pseg1 = rest / 2u;
        if (pseg1 > 8u) { pseg1 = 8u; }
        uint32_t prop  = rest - pseg1;
        if (prop > 8u || prop < 1u) { continue; }
        uint32_t rjw   = (pseg2 < 4u) ? pseg2 : 4u;

        *ctrl1 = CAN_CTRL1_PRESDIV(presdiv - 1u) |
                 CAN_CTRL1_RJW(rjw - 1u)         |
                 CAN_CTRL1_PSEG1(pseg1 - 1u)     |
                 CAN_CTRL1_PSEG2(pseg2 - 1u)     |
                 CAN_CTRL1_PROPSEG(prop - 1u);
        return 0;
    }
    return -1;
}

/* ---- Public API -------------------------------------------------------- */
int flexcan_init(const flexcan_config_t *cfg)
{
    FLEXCAN_Type *can = cfg->base;
    uint32_t timing;

    if (calc_timing(cfg->clock_hz, cfg->bitrate, &timing) != 0) { return -1; }

    /* 1. Disable module, select clock source (CLKSRC may only change while disabled) */
    can->MCR |= CAN_MCR_MDIS;
    (void)wait_set(&can->MCR, CAN_MCR_LPMACK, true);
    can->CTRL1 &= ~CAN_CTRL1_CLKSRC;          /* engine clock = CAN_CLK_ROOT */

    /* 2. Enable module */
    can->MCR &= ~CAN_MCR_MDIS;
    (void)wait_set(&can->MCR, CAN_MCR_LPMACK, false);

    /* 3. Soft reset */
    can->MCR |= CAN_MCR_SOFTRST;
    if (!wait_set(&can->MCR, CAN_MCR_SOFTRST, false)) { return -2; }

    /* 4. Freeze mode for configuration */
    enter_freeze(can);

    /* 5. Clear all mailboxes and individual masks */
    for (uint32_t i = 0; i < CAN_NUM_MB; i++) {
        can->MB[i].CS = 0u; can->MB[i].ID = 0u;
        can->MB[i].WORD0 = 0u; can->MB[i].WORD1 = 0u;
        can->RXIMR[i] = 0u;                    /* 0 = don't care -> accept all IDs */
    }

    /* 6. Module configuration */
    uint32_t mcr = can->MCR;
    mcr &= ~(CAN_MCR_MAXMB(0x7Fu) | CAN_MCR_SRXDIS);
    mcr |= CAN_MCR_IRMQ | CAN_MCR_MAXMB(CAN_NUM_MB - 1u);
    if (!cfg->loopback) { mcr |= CAN_MCR_SRXDIS; }   /* don't receive our own frames */
    can->MCR = mcr;

    can->CTRL1 = (can->CTRL1 & CAN_CTRL1_CLKSRC) | timing |
                 (cfg->loopback ? CAN_CTRL1_LPB : 0u);

    can->RXMGMASK = 0u;
    can->RX14MASK = 0u;
    can->RX15MASK = 0u;

    /* 7. Arm RX mailboxes */
    can->MB[CAN_RX_MB_STD0].CS = CAN_CS_CODE(MB_RX_EMPTY);
    can->MB[CAN_RX_MB_STD1].CS = CAN_CS_CODE(MB_RX_EMPTY);
    can->MB[CAN_RX_MB_EXT0].CS = CAN_CS_CODE(MB_RX_EMPTY) | CAN_CS_IDE;
    can->MB[CAN_RX_MB_EXT1].CS = CAN_CS_CODE(MB_RX_EMPTY) | CAN_CS_IDE;

    /* 8. TX mailbox idle */
    can->MB[CAN_TX_MB].CS = CAN_CS_CODE(MB_TX_INACTIVE);

    /* 9. Interrupts: RX mailboxes only, TX completion is polled */
    can->IFLAG1 = 0xFFFFFFFFu;
    can->IMASK1 = CAN_RX_MB_MASK;

    /* 10. Leave freeze -> synchronise to the bus */
    exit_freeze(can);

    nvic_set_priority(cfg->irqn, 5u);
    nvic_enable_irq(cfg->irqn);
    return 0;
}

bool flexcan_send(FLEXCAN_Type *can, const can_frame_t *f, uint32_t timeout_loops)
{
    volatile FLEXCAN_MB_Type *mb = &can->MB[CAN_TX_MB];
    uint8_t dlc = (f->dlc > 8u) ? 8u : f->dlc;

    can->IFLAG1 = 1u << CAN_TX_MB;
    mb->CS = CAN_CS_CODE(MB_TX_INACTIVE);

    mb->ID = f->ext ? CAN_ID_EXT(f->id) : CAN_ID_STD(f->id);
    mb->WORD0 = ((uint32_t)f->data[0] << 24) | ((uint32_t)f->data[1] << 16) |
                ((uint32_t)f->data[2] << 8)  |  (uint32_t)f->data[3];
    mb->WORD1 = ((uint32_t)f->data[4] << 24) | ((uint32_t)f->data[5] << 16) |
                ((uint32_t)f->data[6] << 8)  |  (uint32_t)f->data[7];

    mb->CS = CAN_CS_CODE(MB_TX_DATA) | CAN_CS_DLC(dlc) |
             (f->ext ? (CAN_CS_IDE | CAN_CS_SRR) : 0u) |
             (f->rtr ? CAN_CS_RTR : 0u);

    while (timeout_loops--) {
        if (can->IFLAG1 & (1u << CAN_TX_MB)) {
            can->IFLAG1 = 1u << CAN_TX_MB;     /* w1c */
            return true;
        }
    }
    /* No ACK (e.g. no other node on the bus): abort the pending frame */
    mb->CS = CAN_CS_CODE(MB_TX_INACTIVE);
    can->IFLAG1 = 1u << CAN_TX_MB;
    return false;
}

void flexcan_irq(FLEXCAN_Type *can)
{
    uint32_t flags = can->IFLAG1 & can->IMASK1 & CAN_RX_MB_MASK;

    while (flags) {
        uint32_t n = (uint32_t)__builtin_ctz(flags);
        volatile FLEXCAN_MB_Type *mb = &can->MB[n];
        can_frame_t f;

        uint32_t cs = mb->CS;                  /* reading CS locks the MB */
        uint32_t id = mb->ID;
        uint32_t w0 = mb->WORD0;
        uint32_t w1 = mb->WORD1;
        (void)can->TIMER;                      /* reading TIMER unlocks it */

        f.ext = (cs & CAN_CS_IDE) != 0u;
        f.rtr = (cs & CAN_CS_RTR) != 0u;
        f.id  = f.ext ? (id & 0x1FFFFFFFu) : ((id >> 18) & 0x7FFu);
        f.dlc = (uint8_t)CAN_CS_DLC_GET(cs);
        if (f.dlc > 8u) { f.dlc = 8u; }
        f.timestamp = (uint16_t)(cs & 0xFFFFu);
        f.data[0] = (uint8_t)(w0 >> 24); f.data[1] = (uint8_t)(w0 >> 16);
        f.data[2] = (uint8_t)(w0 >> 8);  f.data[3] = (uint8_t)w0;
        f.data[4] = (uint8_t)(w1 >> 24); f.data[5] = (uint8_t)(w1 >> 16);
        f.data[6] = (uint8_t)(w1 >> 8);  f.data[7] = (uint8_t)w1;

        if (CAN_CS_CODE_GET(cs) == MB_RX_OVERRUN) { s_rx_dropped++; }
        rxq_push(&f);

        /* Re-arm mailbox and clear its flag */
        mb->CS = CAN_CS_CODE(MB_RX_EMPTY) | (n >= CAN_RX_MB_EXT0 ? CAN_CS_IDE : 0u);
        can->IFLAG1 = 1u << n;
        flags &= ~(1u << n);
    }
    dsb();
}
