/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 * Ethernet port (AVB0) used by the KickCAT EtherCAT master stack (https://github.com/leducp/KickCAT),
 * which is licensed separately under the CeCILL-C Free Software License Agreement v1.0.
 * KickCAT is not part of this file; see libraries/ethercat_kickcat/LICENSE_KickCAT.
 */

/*
 * CR52 AVB0 polling MAC layer for the KickCAT AbstractSocket (see sample_apps/ethercat_app/ethercat_kickcat_data).
 * Register sequence, ring layout, cache handling, TX completion and RX polling follow the Linux ravb driver
 * (v6.18 ravb.h / ravb_main.c), restructured into open/tx/rx/close. Polling only, no interrupt unmask.
 * Frame size is variable (<= 512 B, FRAME_BASE window) and padded to 60 B.
 */
#include <stdint.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "serial/r_serial.h"
#include "CMSIS_5/cmsis_rcar.h"
#include "ethercat_kickcat/avb0_regs.h"
#include "ethercat_kickcat/ethercat_kickcat_mac.h"
#include "ethercat_kickcat/cr52_link.h"

#define CPG_MSTPSR2         0xE6152E08UL
#define CPG_AVB0_BIT        (1UL << 11)
#define TX_MAX_BYTES        1536U
#define TX_DESC_N           4U
#define TX_FRM_BASE         0x40A05000UL   /* above RX buffers end 0x40A04800, below DRAM_HI_EXCL */
#define TX_FRM_STRIDE       0x600UL
int mac_tx_ring_init(void);

static uint32_t g_ecmr0, g_ccc0, g_gecmr0, g_rflr0, g_dbat0, g_ric0_0, g_ric1_0, g_ric2_0, g_rcr0;
static uint32_t g_rxi;
uint8_t g_mac[6];

/* ---- MDIO (clause 22) bit-bang through PIR, same method as the Linux ravb mdio-bitbang bus ---- */
#define RAVB_PIR        0x0520UL
#define PIR_MDC         0x1U
#define PIR_MMD         0x2U
#define PIR_MDO         0x4U
#define PIR_MDI         0x8U
#define KC_PHY_ADDR     0U      /* MDIO bus entry e6800000.ethernet-ffffffff:00 on the board, phy_id 0x00221622 */
#define MII_BMCR        0U
#define MII_BMSR        1U
#define BMSR_LINK       0x0004U
static uint32_t g_pir;
static uint32_t rd_avb(uint32_t off);
static void wr_avb(uint32_t off, uint32_t v);
uint64_t mac_ticks(void);
static void mdelay_t(uint32_t ticks) { uint64_t e = mac_ticks() + ticks; while (mac_ticks() < e) { } }
static void pir_set(uint32_t clr, uint32_t set) { g_pir = (g_pir & ~clr) | set; wr_avb(RAVB_PIR, g_pir); }
static void mdio_bit_out(uint32_t b)
{
    pir_set(PIR_MDC, 0U); pir_set(PIR_MDO, b ? PIR_MDO : 0U); mdelay_t(12U);
    pir_set(0U, PIR_MDC); mdelay_t(12U);
}
static uint32_t mdio_bit_in(void)
{
    uint32_t v;
    pir_set(PIR_MDC, 0U); mdelay_t(12U);
    pir_set(0U, PIR_MDC); mdelay_t(12U);
    v = (rd_avb(RAVB_PIR) & PIR_MDI) ? 1U : 0U;
    return v;
}
static void mdio_num_out(uint32_t v, uint32_t n) { while (n--) { mdio_bit_out((v >> n) & 1U); } }
static void mdio_cmd(uint32_t op, uint32_t phy, uint32_t reg)
{
    uint32_t i;
    g_pir = rd_avb(RAVB_PIR);
    pir_set(0U, PIR_MMD);                    /* output */
    for (i = 0U; i < 32U; i++) { mdio_bit_out(1U); }
    mdio_num_out(1U, 2U);                    /* start 01 */
    mdio_num_out(op, 2U);                    /* read 10, write 01 */
    mdio_num_out(phy, 5U);
    mdio_num_out(reg, 5U);
}
static uint32_t mdio_read_v(uint32_t phy, uint32_t reg, uint32_t extra_ta)
{
    uint32_t i, v = 0U;
    mdio_cmd(2U, phy, reg);
    pir_set(PIR_MMD, 0U);                    /* input */
    if (extra_ta != 0U) { (void)mdio_bit_in(); }   /* first turnaround bit: line released (Z) */
    if (mdio_bit_in() != 0U) { for (i = 0U; i < 17U; i++) { (void)mdio_bit_in(); } return 0xFFFFU; }   /* PHY must drive 0 */
    for (i = 0U; i < 16U; i++) { v = (v << 1) | mdio_bit_in(); }
    (void)mdio_bit_in();
    return v;
}
static uint32_t g_ta_extra;
static uint32_t mdio_read(uint32_t phy, uint32_t reg)
{
    uint32_t v = mdio_read_v(phy, reg, g_ta_extra);
    if (v == 0xFFFFU) { g_ta_extra ^= 1U; v = mdio_read_v(phy, reg, g_ta_extra); if (v == 0xFFFFU) { g_ta_extra ^= 1U; } }
    return v;
}
static void mdio_write(uint32_t phy, uint32_t reg, uint32_t val)
{
    mdio_cmd(1U, phy, reg);
    mdio_bit_out(1U); mdio_bit_out(0U);      /* turnaround */
    mdio_num_out(val, 16U);
    pir_set(PIR_MMD, 0U);
    (void)mdio_bit_in();
}

static uint32_t rd_avb(uint32_t off) { return RAVB_REG32(off); }
static void wr_avb(uint32_t off, uint32_t v) { RAVB_REG32(off) = v; }

static uint32_t rd_mem(uint32_t addr) { return *(volatile uint32_t *)(uintptr_t)addr; }
static void wr_mem(uint32_t addr, uint32_t v) { *(volatile uint32_t *)(uintptr_t)addr = v; }

uint64_t mac_ticks(void)
{
    uint32_t lo, hi;
    __asm volatile("mrrc p15, 0, %0, %1, c14" : "=r"(lo), "=r"(hi));
    return ((uint64_t)hi << 32) | lo;
}

uint32_t mac_psr(void) { return rd_avb(RAVB_PSR); }
uint32_t mac_ecmr(void) { return rd_avb(RAVB_ECMR); }

uint32_t mac_cntfrq(void)
{
    uint32_t f;
    __asm volatile("mrc p15, 0, %0, c14, c0, 0" : "=r"(f));
    return f;
}


/* ---- link speed from the PHY (clause 22), applied to GECMR/ECMR ---- */
#define MII_ADVERTISE   4U
#define MII_LPA         5U
#define MII_CTRL1000    9U
#define MII_STAT1000    10U
static uint32_t g_link_speed, g_link_full, g_link_bmsr = 0xFFFFU, g_link_stat1000, g_rx_err;

static int link_probe(void)
{
    uint32_t w, bmcr = 0xFFFFU, bmsr = 0xFFFFU, adv = 0U, lpa = 0U, c1000 = 0U, s1000 = 0U;
    int rc = -4;
    for (w = 0U; w < 60U; w++)   /* up to ~6 s */
    {
        (void)mdio_read(KC_PHY_ADDR, MII_BMSR);   /* latched-low link bit: read twice */
        bmsr = mdio_read(KC_PHY_ADDR, MII_BMSR);
        bmcr = mdio_read(KC_PHY_ADDR, MII_BMCR);
        adv = mdio_read(KC_PHY_ADDR, MII_ADVERTISE); lpa = mdio_read(KC_PHY_ADDR, MII_LPA);
        c1000 = mdio_read(KC_PHY_ADDR, MII_CTRL1000); s1000 = mdio_read(KC_PHY_ADDR, MII_STAT1000);
        if (bmsr == 0xFFFFU) { rc = -4; }
        else { rc = kc_link_resolve(bmcr, bmsr, adv, lpa, c1000, s1000, &g_link_speed, &g_link_full); if (rc == 0) { break; } rc = -4; }
        mdelay_t(1666667U);   /* 100 ms at 16.666667 MHz */
    }
    g_link_bmsr = bmsr; g_link_stat1000 = s1000;
    if (rc != 0)
    {
        kc_put("[KC] LINK error no resolved link (PHY bmsr="); kc_put_hex(bmsr); kc_put(" bmcr="); kc_put_hex(bmcr); kc_put(")\n");
        return -4;
    }
    if (g_link_speed == 10U)
    {
        kc_put("[KC] LINK error 10 Mbit/s is not supported (use a 100 or 1000 Mbit/s link) bmsr="); kc_put_hex(bmsr); kc_put("\n");
        return -5;
    }
    return 0;
}

void mac_link_report(void)
{
    kc_put("[KC] LINK speed="); kc_put(g_link_speed == 1000U ? "1000" : "100");
    kc_put(g_link_full ? " duplex=full" : " duplex=half");
    kc_put(" gecmr=0x"); kc_put_hex(rd_avb(RAVB_GECMR)); kc_put(" bmsr=0x"); kc_put_hex(g_link_bmsr);
    kc_put(" stat1000=0x"); kc_put_hex(g_link_stat1000); kc_put("\n");
}

/* AVB0 receive error and frame counters (Linux ravb.h register map): CEFCR 0x0740 carrier extension errors,
 * FRECR 0x0748 frame receive errors, TSFRCR 0x0750 too-short frames, TLFRCR 0x0758 too-long frames,
 * RFCR 0x0760 residual bit frames, MAFCR 0x0778 multicast address frames; PSR 0x0528 PHY status; RIS0 0x0364. */
void mac_rx_report(void)
{
    uint32_t w0;
    L1C_InvalidateDCacheAddress(RX_RING_BASE + g_rxi * RX_DESC_STRIDE, 8U);
    w0 = rd_mem(RX_RING_BASE + g_rxi * RX_DESC_STRIDE);
    kc_put("[KC] RXSTAT cefcr="); kc_put_hex(rd_avb(0x0740UL)); kc_put(" frecr="); kc_put_hex(rd_avb(0x0748UL));
    kc_put(" tsfrcr="); kc_put_hex(rd_avb(0x0750UL)); kc_put(" tlfrcr="); kc_put_hex(rd_avb(0x0758UL));
    kc_put(" rfcr="); kc_put_hex(rd_avb(0x0760UL)); kc_put(" mafcr="); kc_put_hex(rd_avb(0x0778UL));
    kc_put(" psr="); kc_put_hex(rd_avb(RAVB_PSR)); kc_put(" ris0="); kc_put_hex(rd_avb(RAVB_RIS0));
    kc_put(" ecmr="); kc_put_hex(rd_avb(RAVB_ECMR)); kc_put(" rxdesc="); kc_put_hex(w0);
    kc_put(" rx_err_desc="); kc_put_hex(g_rx_err); kc_put("\n");
}

extern uint32_t __bss_end__;

int mac_open(void)
{
    uint32_t i, n, mstpsr2, mahr0, malr0, csr0, ecmr0, ecmr1, ccc0, dbat0;

    mstpsr2 = rd_mem(CPG_MSTPSR2);
    ccc0 = rd_avb(RAVB_CCC);
    dbat0 = rd_avb(RAVB_DBAT);
    csr0 = rd_avb(RAVB_CSR);
    ecmr0 = rd_avb(RAVB_ECMR);
    mahr0 = rd_avb(RAVB_MAHR);
    malr0 = rd_avb(RAVB_MALR);
    g_ecmr0 = ecmr0; g_ccc0 = ccc0; g_dbat0 = dbat0;
    g_gecmr0 = rd_avb(RAVB_GECMR); g_rflr0 = rd_avb(RAVB_RFLR);
    g_ric0_0 = rd_avb(RAVB_RIC0); g_ric1_0 = rd_avb(RAVB_RIC1); g_ric2_0 = rd_avb(RAVB_RIC2);
    g_rcr0 = rd_avb(RAVB_RCR);

    g_mac[0] = (mahr0 >> 24) & 0xFFU; g_mac[1] = (mahr0 >> 16) & 0xFFU;
    g_mac[2] = (mahr0 >> 8) & 0xFFU;  g_mac[3] = mahr0 & 0xFFU;
    g_mac[4] = (malr0 >> 8) & 0xFFU;  g_mac[5] = malr0 & 0xFFU;
    if (((mstpsr2 & CPG_AVB0_BIT) != 0U) || ((ccc0 & CCC_OPC_MASK) != CCC_OPC_CONFIG) ||
        (dbat0 != 0U) || ((ecmr0 & (ECMR_TE | ECMR_RE)) != 0U) ||
        ((csr0 & CSR_OPS_MASK) != CSR_OPS_CONFIG) ||
        ((g_mac[0] & 0x01U) != 0U) || ((g_mac[0] | g_mac[1] | g_mac[2] | g_mac[3] | g_mac[4] | g_mac[5]) == 0U))
    {
        return -1;
    }
    {
        uint32_t image_end = (uint32_t)(uintptr_t)&__bss_end__;
        uint32_t rx_end = RX_BUF_END;
        if (!((RING_BASE >= DRAM_LO) && (rx_end <= DRAM_HI_EXCL) && (RING_BASE >= image_end))) { return -2; }
    }

    {
        int lrc = link_probe();
        if (lrc != 0) { return lrc; }
    }

    for (i = 0U; i < ((RX_NUM_RING + 1U) * RX_DESC_STRIDE) / 4U; i++) { wr_mem(RX_RING_BASE + 4U * i, 0U); }
    for (i = 0U; i < RX_NUM_RING * (RX_BUF_BYTES / 4U); i++) { wr_mem(RX_BUF_BASE + 4U * i, 0U); }
    for (n = 0U; n < RX_NUM_RING; n++)
    {
        wr_mem(RX_RING_BASE + n * RX_DESC_STRIDE + 4U, RX_BUF_ADDR(n));
        wr_mem(RX_RING_BASE + n * RX_DESC_STRIDE + 0U, (uint32_t)RX_BUF_BYTES);
    }
    wr_mem(RX_RING_BASE + RX_NUM_RING * RX_DESC_STRIDE + 4U, RX_RING_BASE);
    wr_mem(RX_RING_BASE + RX_NUM_RING * RX_DESC_STRIDE + 0U, (uint32_t)DT_LINKFIX << 24);
    for (n = 0U; n < RX_NUM_RING; n++)
    {
        wr_mem(RX_RING_BASE + n * RX_DESC_STRIDE + 0U, ((uint32_t)DT_FEMPTY << 24) | (uint32_t)RX_BUF_BYTES);
    }
    (void)mac_tx_ring_init();

    for (i = 0U; i < DBAT_ENTRY_NUM; i++)
    {
        wr_mem(RING_BASE + i * DESC_SIZE + 0U, (uint32_t)DT_EOS << 24);
        wr_mem(RING_BASE + i * DESC_SIZE + 4U, 0U);
    }
    wr_mem(RING_BASE + TX_QUEUE_OFFSET * DESC_SIZE + 0U, (uint32_t)DT_LINKFIX << 24);
    wr_mem(RING_BASE + TX_QUEUE_OFFSET * DESC_SIZE + 4U, TX_RING_BASE);
    wr_mem(RING_BASE + RX_QUEUE_OFFSET * DESC_SIZE + 0U, (uint32_t)DT_LINKFIX << 24);
    wr_mem(RING_BASE + RX_QUEUE_OFFSET * DESC_SIZE + 4U, RX_RING_BASE);

    L1C_CleanDCacheAddress(RX_RING_BASE, (RX_NUM_RING + 1U) * RX_DESC_STRIDE);
    for (n = 0U; n < RX_NUM_RING; n++) { L1C_CleanDCacheAddress(RX_BUF_ADDR(n), RX_BUF_BYTES); }
    L1C_CleanDCacheAddress(RING_BASE, DBAT_ENTRY_NUM * DESC_SIZE);

    wr_avb(RAVB_DBAT, RING_BASE);
    wr_avb(RAVB_RCR, RCR_VALUE_RCAR);
    wr_avb(RAVB_RIC0, RIC0_VALUE_RCAR);
    wr_avb(RAVB_RIC1, 0U);
    wr_avb(RAVB_RIC2, RIC2_VALUE_RCAR);
    wr_avb(RAVB_CCC, (ccc0 & ~CCC_OPC_MASK) | CCC_OPC_OPERATION);
    wr_avb(RAVB_RFLR, RFLR_VALUE_RCAR);
    wr_avb(RAVB_GECMR, (g_link_speed == 1000U) ? GECMR_SPEED_1000 : GECMR_SPEED_100);   /* ravb_set_rate_rcar */
    wr_avb(RAVB_ECMR, ((ecmr0 & ~ECMR_DM) | ECMR_ZPF | (g_link_full ? ECMR_DM : 0U) | ECMR_RE));
    ecmr1 = rd_avb(RAVB_ECMR);
    wr_avb(RAVB_TGC, TGC_TQP_AVBMODE1 | 0x00112200UL);
    wr_avb(RAVB_TCCR, TCCR_TFEN);
    wr_avb(RAVB_MAHR, mahr0);
    wr_avb(RAVB_MALR, malr0);
    if ((ecmr1 & ECMR_RE) == 0U) { return -3; }
    wr_avb(RAVB_ECMR, rd_avb(RAVB_ECMR) | ECMR_TE);
    g_rxi = 0U;
    return 0;
}

/* Duplicate-TX fix. Arming ONE descriptor [FSINGLE, LINKFIX->self] for every frame. After sending, the DMA
 * writes FEMPTY and follows LINKFIX back to the same descriptor; re-arming it while the queue is still being scanned
 * lets the engine send it on its own and again on our TSRQ0 (2nd frame seen twice 4.8-14.5 us apart).
 * Fix: ring of TX_DESC_N descriptors + LINKFIX, own frame buffer each, rotate (Linux ravb_start_xmit uses a ring
 * with LINKFIX at the end and writes the descriptor type last); wait for TSRQ0 clear before arming. */
static uint32_t g_txi;
uint32_t g_tx_stale;
int mac_tx_ring_init(void)
{
    uint32_t i;
    for (i = 0U; i < TX_DESC_N; i++) { wr_mem(TX_RING_BASE + 8U * i, 0U); wr_mem(TX_RING_BASE + 8U * i + 4U, 0U); }
    wr_mem(TX_RING_BASE + 8U * TX_DESC_N, (uint32_t)DT_LINKFIX << 24);
    wr_mem(TX_RING_BASE + 8U * TX_DESC_N + 4U, TX_RING_BASE);
    L1C_CleanDCacheAddress(TX_RING_BASE, 8U * (TX_DESC_N + 1U));
    g_txi = 0U;
    return 0;
}

/* returns bytes written or negative */
int mac_tx(const uint8_t *data, int len)
{
    uint32_t polls, dd, d = TX_RING_BASE + 8U * g_txi, fb = TX_FRM_BASE + TX_FRM_STRIDE * g_txi;
    uint8_t *f = (uint8_t *)(uintptr_t)fb;
    int n = len;
    if (len <= 0 || (uint32_t)len > TX_MAX_BYTES) { return -1; }
    for (polls = 0U; polls < 100000U && (rd_avb(RAVB_TCCR) & TCCR_TSRQ0) != 0U; polls++) { }
    if (polls != 0U) { g_tx_stale++; }
    memcpy(f, data, (size_t)len);
    if (n < (int)FRAME_BYTES) { memset(f + n, 0, (size_t)((int)FRAME_BYTES - n)); n = (int)FRAME_BYTES; }
    memcpy(f + 6, g_mac, 6);   /* source MAC = board MAC, not KickCAT's CADE.. MAC */
    L1C_CleanDCacheAddress(fb, (uint32_t)n);
    wr_mem(d + 4U, fb);
    L1C_CleanDCacheAddress(d, 8U);
    wr_mem(d + 0U, ((uint32_t)DT_FSINGLE << 24) | (uint32_t)n);   /* type written last */
    L1C_CleanDCacheAddress(d, 8U);
    wr_avb(RAVB_TCCR, (rd_avb(RAVB_TCCR) & ~TCCR_TSRQ0) | TCCR_TSRQ0);
    for (polls = 0U; polls < 1000000U; polls++)
    {
        L1C_InvalidateDCacheAddress(d, 8U);
        dd = (rd_mem(d + 0U) >> 24) & 0xFFU;
        if (dd == DT_FEMPTY) { g_txi = (g_txi + 1U) % TX_DESC_N; return len; }
    }
    return -2;
}

/* returns frame length, 0 on timeout */
int mac_rx(uint8_t *out, int max, uint64_t timeout_ticks)
{
    uint64_t t0 = mac_ticks();
    uint32_t w0, dd, len;
    do
    {
        L1C_InvalidateDCacheAddress(RX_RING_BASE + g_rxi * RX_DESC_STRIDE, 8U);
        w0 = rd_mem(RX_RING_BASE + g_rxi * RX_DESC_STRIDE + 0U);
        dd = (w0 >> 24) & 0xFFU;
        if (dd == DT_FSINGLE)
        {
            if ((w0 & 0x2000U) != 0U)   /* RX_EI: error indication (ravb.h RX_DS_CC_BIT): count and recycle */
            {
                g_rx_err++;
                wr_mem(RX_RING_BASE + g_rxi * RX_DESC_STRIDE + 0U, ((uint32_t)DT_FEMPTY << 24) | (uint32_t)RX_BUF_BYTES);
                L1C_CleanDCacheAddress(RX_RING_BASE + g_rxi * RX_DESC_STRIDE, 8U);
                g_rxi = (g_rxi + 1U) % RX_NUM_RING;
                continue;
            }
            L1C_InvalidateDCacheAddress(RX_BUF_ADDR(g_rxi), RX_BUF_BYTES);
            len = w0 & 0x0FFFU;
            if (len > (uint32_t)max) { len = (uint32_t)max; }
            memcpy(out, (const void *)(uintptr_t)RX_BUF_ADDR(g_rxi), len);
            wr_mem(RX_RING_BASE + g_rxi * RX_DESC_STRIDE + 0U, ((uint32_t)DT_FEMPTY << 24) | (uint32_t)RX_BUF_BYTES);
            L1C_CleanDCacheAddress(RX_RING_BASE + g_rxi * RX_DESC_STRIDE, 8U);
            g_rxi = (g_rxi + 1U) % RX_NUM_RING;
            return (int)len;
        }
    } while ((mac_ticks() - t0) < timeout_ticks);
    return 0;
}

void mac_close(mac_rollback_t *r)
{
    wr_avb(RAVB_ECMR, rd_avb(RAVB_ECMR) & ~(ECMR_TE | ECMR_RE | ECMR_DM | ECMR_ZPF));
    wr_avb(RAVB_GECMR, g_gecmr0);
    wr_avb(RAVB_RFLR, g_rflr0);
    wr_avb(RAVB_CCC, (rd_avb(RAVB_CCC) & ~CCC_OPC_MASK) | CCC_OPC_CONFIG);
    wr_avb(RAVB_DBAT, g_dbat0);
    wr_avb(RAVB_RIC0, g_ric0_0);
    wr_avb(RAVB_RIC1, g_ric1_0);
    wr_avb(RAVB_RIC2, g_ric2_0);
    wr_avb(RAVB_RCR, g_rcr0);
    r->ecmr = rd_avb(RAVB_ECMR);
    r->te_re = r->ecmr & (ECMR_TE | ECMR_RE);
    r->ccc = rd_avb(RAVB_CCC);
    r->csr_ops = rd_avb(RAVB_CSR) & CSR_OPS_MASK;
    r->dbat = rd_avb(RAVB_DBAT);
    r->csr0 = rd_avb(RAVB_CSR0);
}
