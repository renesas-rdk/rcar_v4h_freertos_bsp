/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */


#include "can/r_canfd.h"
#include <string.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "interrupts.h"
#include "rcar_utils.h"
#include "module_controller.h"
#include "dmac/dmac.h"


/***********************************************************************************************************************
 * Private global variables
 **********************************************************************************************************************/
static canfd_instance_ctrl_t s_instances[CANFD_MAX_CHANNELS];
static uint32_t              s_unit_users = 0U;

/* Given by the interrupt handlers: a frame was received / the TX buffer finished */
static SemaphoreHandle_t     s_rx_sem[CANFD_MAX_CHANNELS];
static SemaphoreHandle_t     s_tx_sem[CANFD_MAX_CHANNELS];

/* DLC (0-15) to payload length in bytes */
static const uint8_t s_dlc_to_len[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };

/***********************************************************************************************************************
 * Low-level MMIO register access
 **********************************************************************************************************************/
static inline uint32_t canfd_read32(uintptr_t base, uint32_t offset)
{
    uint32_t val = *(volatile uint32_t *)(base + offset);
    __asm__ volatile ("dsb sy" ::: "memory");
    return val;
}

static inline void canfd_write32(uintptr_t base, uint32_t offset, uint32_t val)
{
    *(volatile uint32_t *)(base + offset) = val;
    __asm__ volatile ("dsb sy" ::: "memory");
}

static inline uint8_t canfd_read8(uintptr_t base, uint32_t offset)
{
    uint8_t val = *(volatile uint8_t *)(base + offset);
    __asm__ volatile ("dsb sy" ::: "memory");
    return val;
}

static inline void canfd_write8(uintptr_t base, uint32_t offset, uint8_t val)
{
    *(volatile uint8_t *)(base + offset) = val;
    __asm__ volatile ("dsb sy" ::: "memory");
}

/***********************************************************************************************************************
 * Helper functions
 **********************************************************************************************************************/
/* Wait until (register & mask) == value */
static int32_t canfd_wait_reg(uintptr_t base, uint32_t offset, uint32_t mask, uint32_t value)
{
    uint32_t loops = CANFD_WAIT_LOOPS;

    while ((canfd_read32(base, offset) & mask) != value)
    {
        if (loops-- == 0U)
        {
            return -3;
        }
    }
    return 0;
}

static int32_t canfd_set_channel_mode(uintptr_t base, uint32_t ch, uint32_t mode)
{
    uint32_t ctr = canfd_read32(base, CANFD_CFDCnCTR(ch));

    ctr = (ctr & ~CANFD_CTR_CHMDC_MASK) | mode;
    canfd_write32(base, CANFD_CFDCnCTR(ch), ctr);
    return canfd_wait_reg(base, CANFD_CFDCnSTS(ch), CANFD_STS_MODE_MASK, mode);
}

/* Find the bit timing (80% sample point) that gives exactly the requested bit rate */
static int32_t canfd_calc_timing(uint32_t clock_hz, uint32_t bitrate,
                                 uint32_t max_brp, uint32_t max_tseg1, uint32_t max_tseg2, uint32_t max_sjw,
                                 uint32_t *brp, uint32_t *tseg1, uint32_t *tseg2, uint32_t *sjw)
{
    uint32_t tq;

    for (tq = 25U; tq >= 8U; tq--)
    {
        uint32_t sample_tq = (tq * 80U) / 100U;
        uint32_t t1        = sample_tq - 1U;
        uint32_t t2        = tq - sample_tq;

        if (((clock_hz % (bitrate * tq)) != 0U) || (t1 > max_tseg1) || (t2 > max_tseg2))
        {
            continue;
        }

        *brp = clock_hz / (bitrate * tq);
        if ((*brp == 0U) || (*brp > max_brp))
        {
            continue;
        }

        *tseg1 = t1;
        *tseg2 = t2;
        *sjw   = (t2 < max_sjw) ? t2 : max_sjw;
        return 0;
    }
    return -1;
}

static uint32_t canfd_len_to_dlc(uint32_t len)
{
    uint32_t dlc = 0U;

    while (s_dlc_to_len[dlc] < len)
    {
        dlc++;
    }
    return dlc;
}

static uint32_t canfd_timeout_ticks(uint32_t timeout_ms)
{
    uint32_t ticks = pdMS_TO_TICKS(timeout_ms);

    return (ticks == 0U) ? 1U : ticks;
}

/* Enable / disable the "message received" interrupt of one RX FIFO. Only RFIE/RFIM change, the rest is kept. */
static void canfd_rx_irq_set(uintptr_t base, uint32_t fifo, bool enable)
{
    uint32_t val = canfd_read32(base, CANFD_CFDRFCC(fifo));

    val = enable ? (val | CANFD_RFCC_RFIE | CANFD_RFCC_RFIM_EVERY) : (val & ~(CANFD_RFCC_RFIE | CANFD_RFCC_RFIM_EVERY));
    canfd_write32(base, CANFD_CFDRFCC(fifo), val);
}

/* Enable / disable one RX FIFO. RFE must be written on its own, after the other RFCC bits are set. */
static void canfd_rx_fifo_enable(uintptr_t base, uint32_t fifo, bool enable)
{
    uint32_t val = canfd_read32(base, CANFD_CFDRFCC(fifo));

    val = enable ? (val | CANFD_RFCC_RFE) : (val & ~CANFD_RFCC_RFE);
    canfd_write32(base, CANFD_CFDRFCC(fifo), val);
}

/* Enable / disable the TX complete interrupt of one TX buffer (task context) */
static void canfd_tx_irq_set(uintptr_t base, uint32_t buf, bool enable)
{
    uint32_t off = CANFD_CFDTMIEC(buf / 32U);
    uint32_t bit = 1UL << (buf % 32U);
    uint32_t val;

    taskENTER_CRITICAL();
    val = canfd_read32(base, off);
    val = enable ? (val | bit) : (val & ~bit);
    canfd_write32(base, off, val);
    taskEXIT_CRITICAL();
}

/***********************************************************************************************************************
 * Debug helpers (set CANFD_DEBUG to 0 to remove)
 **********************************************************************************************************************/
static volatile uint32_t s_dbg_global_isr = 0U;   /* number of times the global interrupt ran */
static volatile uint32_t s_dbg_ch_isr     = 0U;   /* number of times the channel interrupt ran */
static volatile uint64_t s_dbg_tx_start   = 0U;   /* timer count when the last transmission was started */
static volatile uint64_t s_dbg_tx_isr_time = 0U;  /* timer count when the TX complete interrupt ran */

#if CANFD_DEBUG
static void canfd_dbg_dump(const char *what, const canfd_instance_ctrl_t *p_ctrl)
{
    uintptr_t base = p_ctrl->base_addr;
    uint32_t  ch   = p_ctrl->channel;
    uint32_t  buf  = ch * CANFD_TX_BUFFERS_PER_CH;

    printf("  [CANFD dbg] %s (ch%lu, mode=%d)\r\n", what, (unsigned long)ch, (int)p_ctrl->cfg.mode);
    printf("    GSTS=%08lX GCTR=%08lX GERFL=%08lX\r\n",
           (unsigned long)canfd_read32(base, CANFD_CFDGSTS), (unsigned long)canfd_read32(base, CANFD_CFDGCTR),
           (unsigned long)canfd_read32(base, 0x0090U));
    printf("    CnSTS=%08lX CnCTR=%08lX CnERFL=%08lX CnNCFG=%08lX CnFDCFG=%08lX\r\n",
           (unsigned long)canfd_read32(base, CANFD_CFDCnSTS(ch)), (unsigned long)canfd_read32(base, CANFD_CFDCnCTR(ch)),
           (unsigned long)canfd_read32(base, CANFD_CFDCnERFL(ch)), (unsigned long)canfd_read32(base, CANFD_CFDCnNCFG(ch)),
           (unsigned long)canfd_read32(base, CANFD_CFDCnFDCFG(ch)));
    printf("    RFCC=%08lX RFSTS=%08lX | TMSTS=%02X TMIEC=%08lX\r\n",
           (unsigned long)canfd_read32(base, CANFD_CFDRFCC(ch)), (unsigned long)canfd_read32(base, CANFD_CFDRFSTS(ch)),
           (unsigned)canfd_read8(base, CANFD_CFDTMSTS(buf)),
           (unsigned long)canfd_read32(base, CANFD_CFDTMIEC(buf / 32U)));
    printf("    ISR count: global=%lu channel=%lu\r\n", (unsigned long)s_dbg_global_isr, (unsigned long)s_dbg_ch_isr);
    printf("    CPG CANFDCKCR=%08lX (driver assumes clock %lu Hz, bit timing uses it)\r\n",
           (unsigned long)canfd_read32(0xE6150000UL, 0x0878U), (unsigned long)
           ((p_ctrl->cfg.clock_hz != 0U) ? p_ctrl->cfg.clock_hz : CANFD_DEFAULT_CLOCK_HZ));
}
#define CANFD_DBG_DUMP(what, p_ctrl)    canfd_dbg_dump((what), (p_ctrl))
#else
#define CANFD_DBG_DUMP(what, p_ctrl)    ((void)0)
#endif

/* Public: lets the application dump the registers of a channel at any point */
void R_CANFD_DebugDump(const canfd_instance_ctrl_t * const p_ctrl, const char * const what)
{
#if CANFD_DEBUG
    if (p_ctrl != NULL)
    {
        canfd_dbg_dump(what, p_ctrl);
    }
#else
    (void)p_ctrl;
    (void)what;
#endif
}

/***********************************************************************************************************************
 * Interrupt handlers
 **********************************************************************************************************************/
/* Global interrupt: a message was stored in an RX FIFO */
static void canfd_global_isr(void *data)
{
    BaseType_t woken = pdFALSE;
    uint32_t   ch;

    (void)data;
    s_dbg_global_isr++;

    for (ch = 0U; ch < CANFD_MAX_CHANNELS; ch++)
    {
        uint32_t sts;

        if (!s_instances[ch].is_open)
        {
            continue;
        }

        sts = canfd_read32(CANFD_BASE_ADDR, CANFD_CFDRFSTS(ch));
        if ((sts & CANFD_RFSTS_RFIF) != 0U)
        {
            /* Clear the flag first, otherwise the interrupt fires again */
            canfd_write32(CANFD_BASE_ADDR, CANFD_CFDRFSTS(ch), sts & CANFD_RFSTS_KEEP_MASK);
            (void)xSemaphoreGiveFromISR(s_rx_sem[ch], &woken);
        }
    }

    portYIELD_FROM_ISR(woken);
}

/* Channel interrupt (shared by all channels): a TX buffer finished (sent or aborted) */
static void canfd_channel_isr(void *data)
{
    BaseType_t woken = pdFALSE;
    uint32_t   ch;

    (void)data;
    s_dbg_ch_isr++;

    for (ch = 0U; ch < CANFD_MAX_CHANNELS; ch++)
    {
        uint32_t buf = ch * CANFD_TX_BUFFERS_PER_CH;
        uint32_t off = CANFD_CFDTMIEC(buf / 32U);
        uint32_t bit = 1UL << (buf % 32U);
        uint32_t en;

        if (!s_instances[ch].is_open)
        {
            continue;
        }

        en = canfd_read32(CANFD_BASE_ADDR, off);
        if (((en & bit) != 0U) && ((canfd_read8(CANFD_BASE_ADDR, CANFD_CFDTMSTS(buf)) & CANFD_TMSTS_TMTRF_MASK) != 0U))
        {
            /* The flag is cleared by R_CANFD_Send, so mask the interrupt until the next transmission */
            canfd_write32(CANFD_BASE_ADDR, off, en & ~bit);
#if CANFD_DEBUG
            s_dbg_tx_isr_time = R_UTILS_GetTimerCounter();
#endif
            (void)xSemaphoreGiveFromISR(s_tx_sem[ch], &woken);
        }
    }

    portYIELD_FROM_ISR(woken);
}

static void canfd_free_semaphores(uint32_t channel)
{
    if (s_rx_sem[channel] != NULL)
    {
        vSemaphoreDelete(s_rx_sem[channel]);
        s_rx_sem[channel] = NULL;
    }
    if (s_tx_sem[channel] != NULL)
    {
        vSemaphoreDelete(s_tx_sem[channel]);
        s_tx_sem[channel] = NULL;
    }
}

static void canfd_irq_install(unsigned int id, IrqHandlerFn handler)
{
    Irq_SetupEntry(id, handler, NULL);
    Irq_SetPriority(id, IPRIORITY(CANFD_IRQ_PRIORITY));
    Irq_Enable(id);
}

/***********************************************************************************************************************
 * Unit (shared by all channels) initialization
 **********************************************************************************************************************/
static int32_t canfd_unit_init(void)
{
    uint32_t i;
    int32_t  ret;
    uintptr_t base = CANFD_BASE_ADDR;

    /* 1. Program the CAN-FD clock (0x9 = 80 MHz CAN-FD clock; the CAN core sees 40 MHz, see CANFD_DEFAULT_CLOCK_HZ).
     *    A CPG register is written by writing the inverse of the value to CPGWPR first, then the value itself. */
    if (canfd_read32(CANFD_CPG_BASE, CANFD_CPG_CANFDCKCR) != CANFD_CPG_CANFDCKCR_80MHZ)
    {
#if CANFD_DEBUG
        printf("  [CANFD dbg] CANFDCKCR was 0x%08lX, programming 0x%08lX (80 MHz)\r\n",
               (unsigned long)canfd_read32(CANFD_CPG_BASE, CANFD_CPG_CANFDCKCR),
               (unsigned long)CANFD_CPG_CANFDCKCR_80MHZ);
#endif
        canfd_write32(CANFD_CPG_BASE, CANFD_CPG_WPR, ~CANFD_CPG_CANFDCKCR_80MHZ);
        canfd_write32(CANFD_CPG_BASE, CANFD_CPG_CANFDCKCR, CANFD_CPG_CANFDCKCR_80MHZ);
        (void)canfd_wait_reg(CANFD_CPG_BASE, CANFD_CPG_CANFDCKCR, 0xFFFFFFFFUL, CANFD_CPG_CANFDCKCR_80MHZ);
    }

    /* 2. Wait for the CAN RAM initialization, then enter global reset mode */
    ret = canfd_wait_reg(base, CANFD_CFDGSTS, CANFD_GSTS_GRAMINIT, 0U);
    if (ret != 0)
    {
        return ret;
    }

    canfd_write32(base, CANFD_CFDGCTR, CANFD_GCTR_GMDC_RESET);
    ret = canfd_wait_reg(base, CANFD_CFDGSTS, CANFD_GSTS_MODE_MASK, CANFD_GCTR_GMDC_RESET);
    if (ret != 0)
    {
        return ret;
    }

    /* 3. Global settings: CAN-FD clock = clkc, no RX buffers */
    canfd_write32(base, CANFD_CFDGCFG, 0U);
    canfd_write32(base, CANFD_CFDGFDCFG, 0U);
    canfd_write32(base, CANFD_CFDRMNB, 0U);

    /* RX FIFO <channel>: 4 messages, 64 bytes payload. These bits can only be written in global reset mode.
     * RFE is NOT part of this write: it is set by a separate write (see canfd_rx_fifo_enable),
     * otherwise it is ignored. The FIFO interrupt (RFIE/RFIM) is switched on per channel in R_CANFD_Open. */
    for (i = 0U; i < CANFD_MAX_CHANNELS; i++)
    {
        canfd_write32(base, CANFD_CFDRFCC(i), CANFD_RFCC_RFPLS_64 | CANFD_RFCC_RFDC_4);
    }

    /* 4. Acceptance filter: every channel owns 1 rule, that accepts all frames and stores them in RX FIFO <channel> */
    for (i = 0U; i < (CANFD_MAX_CHANNELS / 2U); i++)
    {
        canfd_write32(base, CANFD_CFDGAFLCFG(i), (1UL << 16) | 1UL);
    }

    canfd_write32(base, CANFD_CFDGAFLECTR, CANFD_GAFLECTR_AFLDAE);
    for (i = 0U; i < CANFD_MAX_CHANNELS; i++)
    {
        canfd_write32(base, CANFD_CFDGAFLID(i), 0U);
        canfd_write32(base, CANFD_CFDGAFLM(i), 0U);
        canfd_write32(base, CANFD_CFDGAFLP0(i), 0U);
        canfd_write32(base, CANFD_CFDGAFLP1(i), 1UL << i);
    }
    canfd_write32(base, CANFD_CFDGAFLECTR, 0U);

    /* 5. Enter global operation mode */
    canfd_write32(base, CANFD_CFDGCTR, CANFD_GCTR_GMDC_OP);
    ret = canfd_wait_reg(base, CANFD_CFDGSTS, CANFD_GSTS_MODE_MASK, CANFD_GCTR_GMDC_OP);
    if (ret != 0)
    {
        return ret;
    }

    /* 6. Hook the interrupts (they only fire once a channel enables its RX FIFO / TX buffer interrupt) */
    canfd_irq_install(INTID_CANFD_GLOBAL, canfd_global_isr);
    canfd_irq_install(INTID_CANFD_CH, canfd_channel_isr);
    return 0;
}

static void canfd_unit_deinit(void)
{
    Irq_RemoveEntry(INTID_CANFD_GLOBAL);
    Irq_RemoveEntry(INTID_CANFD_CH);

    canfd_write32(CANFD_BASE_ADDR, CANFD_CFDGCTR, CANFD_GCTR_GMDC_RESET);
    (void)canfd_wait_reg(CANFD_BASE_ADDR, CANFD_CFDGSTS, CANFD_GSTS_MODE_MASK, CANFD_GCTR_GMDC_RESET);
}

/***********************************************************************************************************************
 * RX by DMA (optional): only used when canfd_cfg_t.use_dma = true. Otherwise none of this code runs.
 *
 * What it does
 *   The task still calls R_CANFD_Receive. Instead of reading the RX FIFO registers one by one with the CPU, the
 *   DMAC copies the whole FIFO access window (RFID, RFPTR, RFFDSTS, RFDF0..RFDF15 = 19 words = 76 bytes) into a
 *   buffer in memory, and the DMAC transfer-end interrupt wakes the task. The CPU then only decodes the buffer.
 *
 * Flow of one received frame (R_CANFD_Receive, use_dma = true)
 *   1. A frame is stored in the RX FIFO of the channel -> RX FIFO interrupt -> semaphore -> the task wakes up.
 *      (The RX FIFO interrupt stays enabled: it is how the driver learns that a frame is waiting.)
 *   2. canfd_dma_receive_frame starts one DMAC transfer: source = FIFO window, destination = s_dma_raw[channel].
 *   3. DMAC transfer-end interrupt -> canfd_dma_callback -> semaphore -> the task wakes up again.
 *   4. The task decodes the buffer into canfd_frame_t and makes sure the FIFO entry is released.
 *
 * Why the DMAC is started in "auto-request" mode (and not by the CAN FD DMA request)
 *   The hardware manual describes a CAN FD DMA request (CFDCDTCT.RFDMAEn) that starts the DMAC by itself.
 *   On the R-Car V4H board it never reached the DMAC: the DMAC channel stayed armed (DE = 1, TCR unchanged,
 *   DREQOS = 0 also with DREQOSEN = 1) while CAN reported "DMA transfer ongoing" (CFDCDTSTS.RFDMASTSn = 1).
 *   Therefore CFDCDTCT.RFDMAEn is NOT used. Auto-request mode starts the transfer at once, so the driver starts it
 *   after the RX interrupt told it that a frame is there. The copy itself is still done by the DMAC.
 *
 * Things to know when reviewing
 *   - The FIFO window is read with 4-byte units: 19 units = exactly RFID + RFPTR + RFFDSTS + 64 data bytes
 *     (RFPLS = 64 bytes, set in canfd_unit_init). The manual says the window must be read "no more, no less".
 *   - After the last configured payload byte is read, the FIFO pointer may move on by itself (documented for the
 *     DMA request mode). Whether it also does so in auto-request mode is checked at run time: the message count
 *     (RFSTS.RFMC) is compared before and after the copy, and CFDRFPCTR is written only if the entry is still there.
 *     (If another frame arrives during the copy this check can not tell the two cases apart; a frame is lost then.)
 *   - One DMAC channel per CAN channel: SYS-DMAC1 channel (CANFD_DMA_RX_CHANNEL_BASE + CAN channel).
 *     SYS-DMAC1 channels 14 and 15 are used by MSIOF4 (SPI), keep CANFD_DMA_RX_CHANNEL_BASE + 7 below 14.
 *   - TX by DMA is not available: the DMAC request table has no CAN FD TX entry. R_CANFD_Send is unchanged.
 *   - The DMA buffers are cache-line (64 byte) aligned and invalidated before and after the copy.
 **********************************************************************************************************************/
#ifndef CANFD_DMA_INSTANCE
#define CANFD_DMA_INSTANCE          DMAC_SYS1
#endif
#ifndef CANFD_DMA_RX_CHANNEL_BASE
#define CANFD_DMA_RX_CHANNEL_BASE   0U      /* DMAC channel of CAN channel n = CANFD_DMA_RX_CHANNEL_BASE + n */
#endif

#define CANFD_DMA_RX_WORDS          19U     /* RFID + RFPTR + RFFDSTS + 16 data words (RFPLS = 64 bytes) */
#define CANFD_DMA_RAW_WORDS         32U     /* buffer per channel: 128 bytes = 2 cache lines, no sharing between channels */
#define CANFD_RFSTS_RFMC_SHIFT      8U      /* CFDRFSTS.RFMC[7:0]: number of messages in the FIFO */
#define CANFD_RFSTS_RFMC_MASK       0xFFU

/* DMAC request of the RX FIFO. In auto-request mode the DMAC does not use it, but R_DMAC_Open wants a valid one. */
static const dmac_request_t s_canfd_dma_rx_request[CANFD_MAX_CHANNELS] =
{
    DMAC_REQUEST_CANFD_RF0_RX, DMAC_REQUEST_CANFD_RF1_RX, DMAC_REQUEST_CANFD_RF2_RX, DMAC_REQUEST_CANFD_RF3_RX,
    DMAC_REQUEST_CANFD_RF4_RX, DMAC_REQUEST_CANFD_RF5_RX, DMAC_REQUEST_CANFD_RF6_RX, DMAC_REQUEST_CANFD_RF7_RX
};

static SemaphoreHandle_t s_dma_sem[CANFD_MAX_CHANNELS];     /* given by the DMAC transfer-end interrupt */
static volatile bool     s_dma_error[CANFD_MAX_CHANNELS];   /* set by the callback when the DMAC reports an error */
static bool              s_dma_open[CANFD_MAX_CHANNELS];    /* DMAC channel + semaphore of this CAN channel are ready */
static uint32_t          s_dma_raw[CANFD_MAX_CHANNELS][CANFD_DMA_RAW_WORDS] __attribute__((aligned(64)));

static dmac_id_t canfd_dma_id(uint32_t channel)
{
    dmac_id_t id = { CANFD_DMA_INSTANCE, (dmac_channel_t)(CANFD_DMA_RX_CHANNEL_BASE + channel) };

    return id;
}

/* DMAC interrupt callback (runs in the DMAC interrupt): the frame is in memory, or the DMAC reported an error */
static void canfd_dma_callback(dmac_event_t event, void *p_context)
{
    uint32_t   channel = (uint32_t)(uintptr_t)p_context;
    BaseType_t woken   = pdFALSE;

    if (event != DMAC_EVENT_TRANSFER_END)
    {
        s_dma_error[channel] = true;
    }
    (void)xSemaphoreGiveFromISR(s_dma_sem[channel], &woken);
    portYIELD_FROM_ISR(woken);
}

/* Open the DMAC channel of a CAN channel with its interrupt. Called by R_CANFD_Open when use_dma = true. */
static int32_t canfd_dma_open(uint32_t channel)
{
    dmac_cfg_t cfg;

    s_dma_sem[channel] = xSemaphoreCreateBinary();
    if (s_dma_sem[channel] == NULL)
    {
        return -1;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.request    = s_canfd_dma_rx_request[channel];
    cfg.p_callback = canfd_dma_callback;                   /* callback given = DMAC transfer-end interrupt is used */
    cfg.p_context  = (void *)(uintptr_t)channel;
    if (R_DMAC_Open(canfd_dma_id(channel), &cfg) != DMAC_SUCCESS)
    {
        vSemaphoreDelete(s_dma_sem[channel]);
        s_dma_sem[channel] = NULL;
        return -4;
    }

    s_dma_open[channel] = true;
    return 0;
}

/* Release the DMAC channel. Safe to call when DMA was not opened. Called by R_CANFD_Close and the open error path. */
static void canfd_dma_close(uint32_t channel)
{
    if (!s_dma_open[channel])
    {
        return;
    }

    s_dma_open[channel] = false;
    (void)R_DMAC_Close(canfd_dma_id(channel));
    vSemaphoreDelete(s_dma_sem[channel]);
    s_dma_sem[channel] = NULL;
}

/* Receive one frame with DMA. The caller (R_CANFD_Receive) has checked that the RX FIFO is not empty.
 * Returns 0 = frame decoded into p_frame, -2 = DMAC did not finish in time, -5 = DMAC error. */
static int32_t canfd_dma_receive_frame(canfd_instance_ctrl_t * const p_ctrl, canfd_frame_t * const p_frame,
                                       uint32_t timeout_ms)
{
    const uint32_t  channel = p_ctrl->channel;
    const uintptr_t base    = p_ctrl->base_addr;
    uint32_t * const raw    = s_dma_raw[channel];
    dmac_id_t       id      = canfd_dma_id(channel);
    dmac_transfer_t xfer;
    uint32_t        count_before, count_after, ptr, fdsts, len, i;

    count_before = (canfd_read32(base, CANFD_CFDRFSTS(channel)) >> CANFD_RFSTS_RFMC_SHIFT) & CANFD_RFSTS_RFMC_MASK;

    (void)xSemaphoreTake(s_dma_sem[channel], 0U);          /* drop a stale give */
    s_dma_error[channel] = false;
    R_UTILS_InvalidateDCache((uint32_t)(uintptr_t)raw, CANFD_DMA_RAW_WORDS * sizeof(uint32_t));

    /* Source = FIFO access window (fixed address of this FIFO), destination = memory buffer. Auto-request: starts now. */
    xfer.src      = base + CANFD_CFDRFID(channel);
    xfer.dst      = (uintptr_t)raw;
    xfer.count    = CANFD_DMA_RX_WORDS;
    xfer.unit     = DMAC_UNIT_4BYTE;
    xfer.src_mode = DMAC_ADDR_INCREMENT;
    xfer.dst_mode = DMAC_ADDR_INCREMENT;
    if (R_DMAC_TransferAuto(id, &xfer) != DMAC_SUCCESS)
    {
        return -5;
    }

    /* Sleep until the DMAC transfer-end interrupt */
    if (xSemaphoreTake(s_dma_sem[channel], canfd_timeout_ticks(timeout_ms)) != pdTRUE)
    {
        /* Abort: closing the channel stops it, then open it again for the next frame */
        canfd_dma_close(channel);
        (void)canfd_dma_open(channel);
        return -2;
    }
    if (s_dma_error[channel])
    {
        return -5;
    }

    /* The DMAC wrote the buffer behind the cache: drop the stale cache lines, then decode */
    R_UTILS_InvalidateDCache((uint32_t)(uintptr_t)raw, CANFD_DMA_RAW_WORDS * sizeof(uint32_t));

    ptr   = raw[1];
    fdsts = raw[2];
    memset(p_frame, 0, sizeof(*p_frame));
    p_frame->extended = ((raw[0] & CANFD_ID_IDE) != 0U);
    p_frame->id       = raw[0] & CANFD_ID_MASK;
    p_frame->fd       = ((fdsts & CANFD_FDSTS_FDF) != 0U);
    p_frame->brs      = ((fdsts & CANFD_FDSTS_BRS) != 0U);

    len = s_dlc_to_len[ptr >> 28];
    if (!p_frame->fd && (len > 8U))
    {
        len = 8U;
    }
    p_frame->len = (uint8_t)len;

    for (i = 0U; i < len; i++)
    {
        p_frame->data[i] = (uint8_t)(raw[3U + (i / 4U)] >> (8U * (i % 4U)));
    }

    /* Release the FIFO entry, unless the FIFO already did it after the last payload byte was read */
    count_after = (canfd_read32(base, CANFD_CFDRFSTS(channel)) >> CANFD_RFSTS_RFMC_SHIFT) & CANFD_RFSTS_RFMC_MASK;
    if (count_after >= count_before)
    {
        canfd_write32(base, CANFD_CFDRFPCTR(channel), CANFD_RFPCTR_NEXT);
    }
#if CANFD_DEBUG
    printf("  [CANFD dbg] RX by DMA (ch%lu): RFID=%08lX RFPTR=%08lX RFFDSTS=%08lX, FIFO count %lu -> %lu (%s)\r\n",
           (unsigned long)channel, (unsigned long)raw[0], (unsigned long)ptr, (unsigned long)fdsts,
           (unsigned long)count_before, (unsigned long)count_after,
           (count_after >= count_before) ? "popped by the driver" : "popped by the FIFO itself");
#endif
    return 0;
}

/***********************************************************************************************************************
 * Public APIs
 **********************************************************************************************************************/
int32_t R_CANFD_Open(uint32_t channel, const canfd_cfg_t * const p_cfg, canfd_instance_ctrl_t ** const pp_ctrl)
{
    canfd_instance_ctrl_t *p_ctrl;
    uint32_t clock_hz;
    uint32_t brp, tseg1, tseg2, sjw;
    uint32_t ncfg, dcfg = 0U, fdcfg;
    uint32_t ctr;
    int32_t  ret;
    uintptr_t base = CANFD_BASE_ADDR;

    if ((channel >= CANFD_MAX_CHANNELS) || (p_cfg == NULL) || (pp_ctrl == NULL) || (p_cfg->nominal_bitrate == 0U))
    {
        return -1;
    }

    p_ctrl = &s_instances[channel];
    if (p_ctrl->is_open)
    {
        return -1;
    }

    clock_hz = (p_cfg->clock_hz != 0U) ? p_cfg->clock_hz : CANFD_DEFAULT_CLOCK_HZ;

    /* 1. Calculate the bit timing */
    if (canfd_calc_timing(clock_hz, p_cfg->nominal_bitrate,
                          CANFD_NOM_MAX_BRP, CANFD_NOM_MAX_TSEG1, CANFD_NOM_MAX_TSEG2, CANFD_NOM_MAX_SJW,
                          &brp, &tseg1, &tseg2, &sjw) != 0)
    {
        return -1;
    }
    ncfg = ((tseg2 - 1U) << 25) | ((tseg1 - 1U) << 17) | ((sjw - 1U) << 10) | (brp - 1U);

    if (p_cfg->data_bitrate != 0U)
    {
        if (canfd_calc_timing(clock_hz, p_cfg->data_bitrate,
                              CANFD_DAT_MAX_BRP, CANFD_DAT_MAX_TSEG1, CANFD_DAT_MAX_TSEG2, CANFD_DAT_MAX_SJW,
                              &brp, &tseg1, &tseg2, &sjw) != 0)
        {
            return -1;
        }
        dcfg  = ((sjw - 1U) << 24) | ((tseg2 - 1U) << 16) | ((tseg1 - 1U) << 8) | (brp - 1U);
        fdcfg = CANFD_FDCFG_FDOE;

        /* Transceiver delay compensation is needed at high data bit rates */
        if (p_cfg->data_bitrate > CANFD_TDC_MIN_BITRATE)
        {
            fdcfg |= CANFD_FDCFG_TDCE | CANFD_FDCFG_TDCO((tseg1 + 1U) * brp);
        }
    }
    else
    {
        fdcfg = CANFD_FDCFG_CLOE;
    }

    /* 2. Initialize the shared unit when the first channel is opened */
    if (s_unit_users == 0U)
    {
        ret = canfd_unit_init();
        if (ret != 0)
        {
            return ret;
        }
    }
    s_unit_users++;

    memset(p_ctrl, 0, sizeof(*p_ctrl));
    p_ctrl->channel   = channel;
    p_ctrl->base_addr = base;
    p_ctrl->cfg       = *p_cfg;

    s_rx_sem[channel] = xSemaphoreCreateBinary();
    s_tx_sem[channel] = xSemaphoreCreateBinary();
    if ((s_rx_sem[channel] == NULL) || (s_tx_sem[channel] == NULL))
    {
        ret = -1;
        goto open_fail;
    }

    /* 3. Channel reset mode: bit timing and FIFO can only be set here */
    canfd_write32(base, CANFD_CFDCnCTR(channel), CANFD_CTR_CHMDC_RESET);
    ret = canfd_wait_reg(base, CANFD_CFDCnSTS(channel), CANFD_STS_MODE_MASK, CANFD_CTR_CHMDC_RESET);
    if (ret != 0)
    {
        goto open_fail;
    }

    canfd_write32(base, CANFD_CFDCnNCFG(channel), ncfg);
    canfd_write32(base, CANFD_CFDCnDCFG(channel), dcfg);
    canfd_write32(base, CANFD_CFDCnFDCFG(channel), fdcfg);
    canfd_write32(base, CANFD_CFDTHLCC(channel), 0U);

    /* RX FIFO <channel> (enabled in canfd_unit_init) raises an interrupt for every received frame */
    canfd_rx_irq_set(base, channel, true);

    /* 4. Test mode must be selected in channel halt mode */
    if (p_cfg->mode != CANFD_MODE_NORMAL)
    {
        ret = canfd_set_channel_mode(base, channel, CANFD_CTR_CHMDC_HALT);
        if (ret != 0)
        {
            goto open_fail;
        }

        ctr = canfd_read32(base, CANFD_CFDCnCTR(channel)) | CANFD_CTR_CTME;
        ctr |= (p_cfg->mode == CANFD_MODE_EXTERNAL_LOOPBACK) ? CANFD_CTR_CTMS_EXTERNAL : CANFD_CTR_CTMS_INTERNAL;
        canfd_write32(base, CANFD_CFDCnCTR(channel), ctr);
    }

    /* 5. Channel communication mode */
    ret = canfd_set_channel_mode(base, channel, CANFD_CTR_CHMDC_COM);
    if (ret != 0)
    {
        goto open_fail;
    }

    /* 6. Enable the RX FIFO (separate write, see canfd_unit_init) */
    canfd_rx_fifo_enable(base, channel, true);

    /* 7. Optional: DMAC channel + interrupt for receiving by DMA (see "RX by DMA" above) */
    if (p_cfg->use_dma)
    {
        ret = canfd_dma_open(channel);
        if (ret != 0)
        {
            goto open_fail;
        }
    }

    p_ctrl->is_open = true;
    *pp_ctrl        = p_ctrl;
    CANFD_DBG_DUMP("Open: channel is in communication mode", p_ctrl);
    return 0;

open_fail:
    /* Make sure no interrupt of this channel stays enabled */
    canfd_rx_irq_set(base, channel, false);
    canfd_rx_fifo_enable(base, channel, false);
    canfd_dma_close(channel);
    canfd_free_semaphores(channel);
    s_unit_users--;
    if (s_unit_users == 0U)
    {
        canfd_unit_deinit();
    }
    return ret;
}

int32_t R_CANFD_Close(canfd_instance_ctrl_t * const p_ctrl)
{
    uintptr_t base;

    if ((p_ctrl == NULL) || !p_ctrl->is_open)
    {
        return -1;
    }

    base = p_ctrl->base_addr;

    /* Stop the interrupts of this channel before anything else */
    p_ctrl->is_open = false;
    canfd_tx_irq_set(base, p_ctrl->channel * CANFD_TX_BUFFERS_PER_CH, false);
    canfd_rx_irq_set(base, p_ctrl->channel, false);
    canfd_rx_fifo_enable(base, p_ctrl->channel, false);
    canfd_dma_close(p_ctrl->channel);

    /* Back to channel reset mode, which also clears the test mode */
    canfd_write32(base, CANFD_CFDCnCTR(p_ctrl->channel), CANFD_CTR_CHMDC_RESET);
    (void)canfd_wait_reg(base, CANFD_CFDCnSTS(p_ctrl->channel), CANFD_STS_MODE_MASK, CANFD_CTR_CHMDC_RESET);

    canfd_free_semaphores(p_ctrl->channel);

    s_unit_users--;
    if (s_unit_users == 0U)
    {
        canfd_unit_deinit();
    }
    return 0;
}

int32_t R_CANFD_Send(canfd_instance_ctrl_t * const p_ctrl, const canfd_frame_t * const p_frame, uint32_t timeout_ms)
{
    uintptr_t base;
    uint32_t  buf;
    uint32_t  len, dlc, words, i;
    uint32_t  id, fdctr = 0U;
    uint8_t   sts;
    TickType_t start;
    TickType_t timeout_ticks;

    if ((p_ctrl == NULL) || !p_ctrl->is_open || (p_frame == NULL))
    {
        return -1;
    }

    base = p_ctrl->base_addr;
    buf  = p_ctrl->channel * CANFD_TX_BUFFERS_PER_CH;   /* TX buffer 0 of this channel */

    len = p_frame->len;
    if (p_frame->fd)
    {
        if (len > CANFD_MAX_PAYLOAD)
        {
            return -1;
        }
        fdctr = CANFD_FDSTS_FDF | (p_frame->brs ? CANFD_FDSTS_BRS : 0U);
    }
    else if (len > 8U)
    {
        return -1;
    }

    dlc   = canfd_len_to_dlc(len);
    words = s_dlc_to_len[dlc] / 4U;
    if ((s_dlc_to_len[dlc] % 4U) != 0U)
    {
        words++;
    }

    timeout_ticks = canfd_timeout_ticks(timeout_ms);

    /* The TX buffer must not be in use */
    start = xTaskGetTickCount();
    while ((canfd_read8(base, CANFD_CFDTMSTS(buf)) & CANFD_TMSTS_TMTRM) != 0U)
    {
        if ((xTaskGetTickCount() - start) >= timeout_ticks)
        {
            CANFD_DBG_DUMP("Send: TX buffer stuck busy before start", p_ctrl);
            return -2;
        }
    }
    canfd_write8(base, CANFD_CFDTMSTS(buf), 0U);

    /* Load identifier, DLC, FD flags and data */
    id = p_frame->id & CANFD_ID_MASK;
    if (p_frame->extended)
    {
        id |= CANFD_ID_IDE;
    }
    canfd_write32(base, CANFD_CFDTMID(buf), id);
    canfd_write32(base, CANFD_CFDTMPTR(buf), dlc << 28);
    canfd_write32(base, CANFD_CFDTMFDCTR(buf), fdctr);
#if CANFD_DEBUG
    printf("  [CANFD dbg] TX raw (ch%lu): fd=%d brs=%d len=%u -> wrote TMFDCTR=%08lX, reads back %08lX; TMPTR=%08lX\r\n",
           (unsigned long)p_ctrl->channel, (int)p_frame->fd, (int)p_frame->brs, (unsigned)p_frame->len,
           (unsigned long)fdctr, (unsigned long)canfd_read32(base, CANFD_CFDTMFDCTR(buf)),
           (unsigned long)canfd_read32(base, CANFD_CFDTMPTR(buf)));
#endif

    for (i = 0U; i < words; i++)
    {
        uint32_t word = 0U;
        uint32_t b;

        for (b = 0U; b < 4U; b++)
        {
            uint32_t pos = (i * 4U) + b;

            if (pos < len)
            {
                word |= (uint32_t)p_frame->data[pos] << (8U * b);
            }
        }
        canfd_write32(base, CANFD_CFDTMDF(buf, i), word);
    }

    /* Start the transmission: enable the TX complete interrupt, then sleep until it fires */
    (void)xSemaphoreTake(s_tx_sem[p_ctrl->channel], 0U);   /* drop a stale give */
    canfd_tx_irq_set(base, buf, true);
#if CANFD_DEBUG
    s_dbg_tx_isr_time = 0U;
    s_dbg_tx_start    = R_UTILS_GetTimerCounter();
#endif
    canfd_write8(base, CANFD_CFDTMC(buf), CANFD_TMC_TMTR);

    start = xTaskGetTickCount();
    for (;;)
    {
        TickType_t elapsed;

        sts = canfd_read8(base, CANFD_CFDTMSTS(buf));
        if ((sts & CANFD_TMSTS_TMTRF_MASK) != 0U)
        {
            break;
        }

        elapsed = xTaskGetTickCount() - start;
        if (elapsed < timeout_ticks)
        {
            (void)xSemaphoreTake(s_tx_sem[p_ctrl->channel], timeout_ticks - elapsed);
            continue;
        }

        {
            /* Nobody acknowledged the frame: abort the request */
            uint32_t loops = CANFD_WAIT_LOOPS;

            canfd_tx_irq_set(base, buf, false);
            CANFD_DBG_DUMP("Send: timeout, no TX complete (before abort)", p_ctrl);
            canfd_write8(base, CANFD_CFDTMC(buf), CANFD_TMC_TMTAR);
            while (((canfd_read8(base, CANFD_CFDTMSTS(buf)) & CANFD_TMSTS_TMTRM) != 0U) && (loops-- != 0U))
            {
            }
            canfd_write8(base, CANFD_CFDTMSTS(buf), 0U);
            return -2;
        }
    }

    canfd_tx_irq_set(base, buf, false);
#if CANFD_DEBUG
    printf("  [CANFD dbg] TX done (ch%lu): TMSTS=%02X CnSTS=%08lX CnERFL=%08lX | ISR global=%lu channel=%lu\r\n",
           (unsigned long)p_ctrl->channel, (unsigned)sts,
           (unsigned long)canfd_read32(base, CANFD_CFDCnSTS(p_ctrl->channel)),
           (unsigned long)canfd_read32(base, CANFD_CFDCnERFL(p_ctrl->channel)),
           (unsigned long)s_dbg_global_isr, (unsigned long)s_dbg_ch_isr);
    {
        /* How long did the frame really take on the wire? Compare with the expected time at the requested bit rate. */
        uint32_t freq = R_UTILS_GetTimerFrequency();
        uint64_t t_end = s_dbg_tx_isr_time;
        uint32_t us = ((freq != 0U) && (t_end > s_dbg_tx_start)) ? (uint32_t)(((t_end - s_dbg_tx_start) * 1000000ULL) / freq) : 0U;

        printf("  [CANFD dbg] TX time: %lu us (timer %lu Hz)", (unsigned long)us, (unsigned long)freq);
        if (!p_frame->fd && (us != 0U))
        {
            /* Classic frame, everything at the nominal rate: bits without stuffing (std 19+8*len+25, ext 39+8*len+25) */
            uint32_t bits = (p_frame->extended ? 39U : 19U) + (8U * len) + 25U;

            printf(", classic frame = %lu bits without stuffing (real: up to +20%%) => nominal rate about %lu..%lu bit/s"
                   " (requested %lu)",
                   (unsigned long)bits, (unsigned long)(((uint64_t)bits * 1000000ULL) / us),
                   (unsigned long)(((uint64_t)bits * 1200000ULL) / us), (unsigned long)p_ctrl->cfg.nominal_bitrate);
        }
        printf("\r\n");
    }
#endif
    if ((sts & CANFD_TMSTS_TMTRF_MASK) != CANFD_TMSTS_TMTRF_CMP)
    {
        CANFD_DBG_DUMP("Send: TX finished but not 'completed' (aborted?)", p_ctrl);
    }
    canfd_write8(base, CANFD_CFDTMSTS(buf), 0U);
    return ((sts & CANFD_TMSTS_TMTRF_MASK) == CANFD_TMSTS_TMTRF_CMP) ? 0 : -2;
}

int32_t R_CANFD_Receive(canfd_instance_ctrl_t * const p_ctrl, canfd_frame_t * const p_frame, uint32_t timeout_ms)
{
    uintptr_t base;
    uint32_t  fifo, id, ptr, fdsts;
    uint32_t  len, words, i;
    TickType_t start;
    TickType_t timeout_ticks;

    if ((p_ctrl == NULL) || !p_ctrl->is_open || (p_frame == NULL))
    {
        return -1;
    }

    base = p_ctrl->base_addr;
    fifo = p_ctrl->channel;

    /* Wait until the RX FIFO is not empty: sleep until the RX interrupt gives the semaphore */
    timeout_ticks = canfd_timeout_ticks(timeout_ms);
    start         = xTaskGetTickCount();
    while ((canfd_read32(base, CANFD_CFDRFSTS(fifo)) & CANFD_RFSTS_RFEMP) != 0U)
    {
        TickType_t elapsed = xTaskGetTickCount() - start;

        if ((timeout_ms == 0U) || (elapsed >= timeout_ticks))
        {
            /* No dump here: waiting for a frame that never comes is normal (the app dumps on a real failure) */
            return -2;
        }
        (void)xSemaphoreTake(s_rx_sem[fifo], timeout_ticks - elapsed);
    }

    /* A frame is in the RX FIFO. With use_dma the DMAC copies it to memory instead of the CPU reading the registers */
    if (p_ctrl->cfg.use_dma)
    {
        return canfd_dma_receive_frame(p_ctrl, p_frame, timeout_ms);
    }

    id    = canfd_read32(base, CANFD_CFDRFID(fifo));
    ptr   = canfd_read32(base, CANFD_CFDRFPTR(fifo));
    fdsts = canfd_read32(base, CANFD_CFDRFFDSTS(fifo));
#if CANFD_DEBUG
    printf("  [CANFD dbg] RX raw (ch%lu): RFID=%08lX RFPTR=%08lX RFFDSTS=%08lX\r\n",
           (unsigned long)p_ctrl->channel, (unsigned long)id, (unsigned long)ptr, (unsigned long)fdsts);
#endif

    memset(p_frame, 0, sizeof(*p_frame));
    p_frame->extended = ((id & CANFD_ID_IDE) != 0U);
    p_frame->id       = id & CANFD_ID_MASK;
    p_frame->fd       = ((fdsts & CANFD_FDSTS_FDF) != 0U);
    p_frame->brs      = ((fdsts & CANFD_FDSTS_BRS) != 0U);

    len = s_dlc_to_len[ptr >> 28];
    if (!p_frame->fd && (len > 8U))
    {
        len = 8U;
    }
    p_frame->len = (uint8_t)len;

    words = (len + 3U) / 4U;
    for (i = 0U; i < words; i++)
    {
        uint32_t word = canfd_read32(base, CANFD_CFDRFDF(fifo, i));
        uint32_t b;

        for (b = 0U; b < 4U; b++)
        {
            uint32_t pos = (i * 4U) + b;

            if (pos < len)
            {
                p_frame->data[pos] = (uint8_t)(word >> (8U * b));
            }
        }
    }

    /* Release the FIFO entry */
    canfd_write32(base, CANFD_CFDRFPCTR(fifo), CANFD_RFPCTR_NEXT);
#if CANFD_DEBUG
    printf("  [CANFD dbg] RX done (ch%lu): FIFO popped, RFSTS now=%08lX | ISR global=%lu channel=%lu\r\n",
           (unsigned long)p_ctrl->channel, (unsigned long)canfd_read32(base, CANFD_CFDRFSTS(fifo)),
           (unsigned long)s_dbg_global_isr, (unsigned long)s_dbg_ch_isr);
#endif
    return 0;
}
