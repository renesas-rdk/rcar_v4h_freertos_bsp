/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "interrupts.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "i2c/r_i2c.h"
#include "dmac/dmac.h"

#define I2C_DMAC_ID(p)    ((dmac_id_t){ (p)->p_cfg->dmac_instance, (p)->p_cfg->dmac_channel })
#include "rcar_utils.h"

static const uintptr_t i2c_base[] = I2C_BASE_TABLE_INIT;
#define I2C_BASE_ADDR(ch)     (i2c_base[(ch)])

/*
 * I2C_DEBUG: set to 1 (here or with -DI2C_DEBUG=1) to print the meaningful registers
 * and the data frames of the I2C transfers. ICRXD is never read by the dump (a read
 * would pop a received byte).
 */

#define I2C_DEBUG 1

#ifndef I2C_DEBUG
#define I2C_DEBUG 0
#endif

/* I2C_DEBUG_IRQ: 1 = also print one line per slave interrupt (one per byte, very verbose, slows the ISR). */
#ifndef I2C_DEBUG_IRQ
#define I2C_DEBUG_IRQ 0
#endif

static const unsigned int s_i2c_intid[I2C_MAX_CHANNELS] = I2C_INTID_TABLE_INIT;
#define INTID_I2C_CH(ch)      (s_i2c_intid[(ch)])

#if I2C_DEBUG
#define I2C_DBG(...)              printf(__VA_ARGS__)
#define I2C_DBG_REGS(tag, base)   i2c_dbg_regs((tag), (base))
#define I2C_DBG_FRAME(tag, p, n)  i2c_dbg_frame((tag), (p), (n))
#define I2C_DBG_DMAC(id, tag)     R_DMAC_DebugDump((id), (tag))
#if I2C_DEBUG_IRQ
#define I2C_DBG_IRQ(...)          printf(__VA_ARGS__)
#else
#define I2C_DBG_IRQ(...)          ((void)0)
#endif

static void i2c_dbg_regs(const char *tag, uintptr_t base)
{
    uint32_t mcr   = mmio_read32(base, R_I2C_ICMCR) & 0xFFU;
    uint32_t msr   = mmio_read32(base, R_I2C_ICMSR) & 0xFFU;
    uint32_t mier  = mmio_read32(base, R_I2C_ICMIER) & 0xFFU;
    uint32_t mar   = mmio_read32(base, R_I2C_ICMAR) & 0xFFU;
    uint32_t dmaer = mmio_read32(base, R_I2C_ICDMAER) & 0xFFU;
    uint32_t ssr   = mmio_read32(base, R_I2C_ICSSR) & 0xFFU;
    uint32_t sier  = mmio_read32(base, R_I2C_ICSIER) & 0xFFU;
    uint32_t scr   = mmio_read32(base, R_I2C_ICSCR) & 0xFFU;
    uint32_t sar   = mmio_read32(base, R_I2C_ICSAR) & 0xFFU;
    uint32_t ccr   = mmio_read32(base, R_I2C_ICCCR) & 0xFFU;
    uint32_t fbscr = mmio_read32(base, R_I2C_ICFBSCR) & 0xFFU;

    printf("[I2C-DBG] %s @0x%08lX\r\n", tag, (unsigned long)base);
    printf("[I2C-DBG]   ICMCR  =0x%02lX (ESG=%lu FSDA=%lu)\r\n", (unsigned long)mcr,
           (unsigned long)(mcr & 1U), (unsigned long)((mcr >> 5) & 1U));
    printf("[I2C-DBG]   ICMSR  =0x%02lX (MNR=%lu MAL=%lu MST=%lu MDE=%lu MDT=%lu MDR=%lu MAT=%lu)\r\n",
           (unsigned long)msr, (unsigned long)((msr >> 6) & 1U), (unsigned long)((msr >> 5) & 1U),
           (unsigned long)((msr >> 4) & 1U), (unsigned long)((msr >> 3) & 1U), (unsigned long)((msr >> 2) & 1U),
           (unsigned long)((msr >> 1) & 1U), (unsigned long)(msr & 1U));
    printf("[I2C-DBG]   ICMIER =0x%02lX  ICMAR=0x%02lX (slave 0x%02lX, %s)\r\n", (unsigned long)mier,
           (unsigned long)mar, (unsigned long)(mar >> 1), (mar & 1U) ? "read" : "write");
    printf("[I2C-DBG]   ICDMAER=0x%02lX (TMDMAE=%lu RMDMAE=%lu)\r\n", (unsigned long)dmaer,
           (unsigned long)(dmaer & 1U), (unsigned long)((dmaer >> 1) & 1U));
    printf("[I2C-DBG]   clock: ICCCR=0x%02lX ICFBSCR=0x%02lX\r\n", (unsigned long)ccr, (unsigned long)fbscr);
    printf("[I2C-DBG]   slave: ICSCR=0x%02lX ICSSR=0x%02lX ICSIER=0x%02lX ICSAR=0x%02lX\r\n",
           (unsigned long)scr, (unsigned long)ssr, (unsigned long)sier, (unsigned long)sar);
    printf("[I2C-DBG]   ICSSR  : GCAR=%lu STM=%lu SSR=%lu SDE=%lu SDT=%lu SDR=%lu SAR=%lu\r\n",
           (unsigned long)((ssr >> 6) & 1U), (unsigned long)((ssr >> 5) & 1U), (unsigned long)((ssr >> 4) & 1U),
           (unsigned long)((ssr >> 3) & 1U), (unsigned long)((ssr >> 2) & 1U), (unsigned long)((ssr >> 1) & 1U),
           (unsigned long)(ssr & 1U));
}

static void i2c_dbg_frame(const char *tag, const uint8_t *p, uint32_t len)
{
    printf("[I2C-DBG] %s (%lu bytes):", tag, (unsigned long)len);
    for (uint32_t i = 0U; i < len; i++)
    {
        printf("%s%02X ", ((i % 16U) == 0U) ? "\r\n[I2C-DBG]   " : "", p[i]);
    }
    printf("\r\n");
}
#else
#define I2C_DBG(...)              ((void)0)
#define I2C_DBG_REGS(tag, base)   ((void)0)
#define I2C_DBG_FRAME(tag, p, n)  ((void)0)
#define I2C_DBG_DMAC(id, tag)     ((void)0)
#define I2C_DBG_IRQ(...)          ((void)0)
#endif

/* ==================== STATIC FUNCTION PROTOTYPES ==================== */
/* Helper functions */
static int32_t  loc_WaitMsrEvent(r_i2c_Unit_t Unit, uint32_t EventMask);
static uint32_t loc_ReadCommon(r_i2c_Unit_t Unit, uint32_t SlaveAddr, uint8_t *Bytes, uint32_t NumBytes);
static dmac_request_t rcar_dma_request_id(r_i2c_Unit_t Unit, bool is_read);


/* DMA functions */
static void rcar_i2c_dma_callback(dmac_event_t event, void *p_context);
static int  rcar_i2c_dma_init(i2c_instance_ctrl_t *p_instance_ctrl);

/* Interrupt functions */
static void r_i2c_isr_handler(void * const p_context);
static void rcar_i2c_irq_recv(i2c_instance_ctrl_t *p_instance_ctrl, uint32_t msr);
static void rcar_i2c_irq_send(i2c_instance_ctrl_t *p_instance_ctrl, uint32_t msr);
static int  RCar_I2C_DisableGICInterrupt(r_i2c_Unit_t Unit);
static int  R_I2C_SetInterruptCallback(r_i2c_Unit_t Unit, IrqHandlerFn handler, void *ctx);
static int  R_I2C_Irq_handler(i2c_instance_ctrl_t *p_instance_ctrl);

/* Slave (target) mode functions */
static void r_i2c_slave_enable(i2c_instance_ctrl_t *p_instance_ctrl);
static void r_i2c_slave_disable(i2c_instance_ctrl_t *p_instance_ctrl);
static void r_i2c_slave_irq(i2c_instance_ctrl_t *p_instance_ctrl);

/* Core I2C functions */
static int      RCar_I2C_Init(i2c_instance_ctrl_t *p_instance_ctrl);
static int      RCar_I2C_Close(i2c_instance_ctrl_t *p_instance_ctrl);
static uint32_t RCar_I2C_Write(i2c_instance_ctrl_t *p_instance_ctrl, uint8_t *Bytes, uint32_t NumBytes);
static uint32_t RCar_I2C_Read(r_i2c_Unit_t Unit, uint32_t SlaveAddr, uint8_t *Bytes, uint32_t NumBytes);
static uint32_t RCar_I2C_ReadRegMap(i2c_instance_ctrl_t *p_instance_ctrl, uint32_t SlaveReg, uint8_t *Bytes, uint32_t NumBytes);

/* Utility functions */
static int i2c_abort_seq_master(i2c_instance_ctrl_t * const p_instance_ctrl);

/* Blocking DMA transfers, selected by R_I2C_Write() / R_I2C_Read() when cfg.dma_enable is set */
static int i2c_write_dma(i2c_master_ctrl_t * const p_ctrl, uint8_t * const p_src, uint32_t const bytes,
                         uint32_t const timeout_ms, bool const use_irq);
static int i2c_read_dma(i2c_master_ctrl_t * const p_ctrl, uint8_t * const p_dest, uint32_t const bytes,
                        uint32_t const timeout_ms, bool const use_irq);


uintptr_t R_I2C_PRV_GetRegbase(r_i2c_Unit_t I2cUnit)
{
    if ((uint32_t)I2cUnit >= (sizeof(i2c_base) / sizeof(i2c_base[0])))
    {
        printf("I2C channel %d not exist!\n", I2cUnit);
        return I2C_INVALID_ADDR;
    }

    return i2c_base[I2cUnit];
}

int R_I2C_Open(i2c_master_ctrl_t * const p_ctrl, i2c_master_cfg_t const * const p_cfg) 
{
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;
    int ret;

    /* Record the configuration on the device for use later */
    p_instance_ctrl->p_cfg             = p_cfg;
    p_instance_ctrl->rate              = p_cfg->rate;
    p_instance_ctrl->slave             = p_cfg->slave;
    p_instance_ctrl->addr_mode         = p_cfg->addr_mode;
    p_instance_ctrl->dma_single        = p_cfg->dma_single;
    p_instance_ctrl->dma_cont          = p_cfg->dma_cont;
    p_instance_ctrl->p_callback        = p_cfg->p_callback;
    p_instance_ctrl->p_context         = p_cfg->p_context;
    p_instance_ctrl->p_callback_memory = NULL;

    p_instance_ctrl->p_buff    = NULL;
    p_instance_ctrl->total     = 0U;
    p_instance_ctrl->remain    = 0U;
    p_instance_ctrl->loaded    = 0U;
    p_instance_ctrl->restart   = false;
    p_instance_ctrl->err       = false;
    p_instance_ctrl->restarted = false;
    p_instance_ctrl->open      = I2C_OPEN;
    /* For DMA only */
    p_instance_ctrl->dmac_is_open = false;

    /* Slave (target) mode bookkeeping. Zeroed/NULL until the application
     * calls R_I2C_SlaveBufferSet(). */
    p_instance_ctrl->slave_mode      = p_cfg->slave_mode;
    p_instance_ctrl->p_slave_rx_buff = NULL;
    p_instance_ctrl->slave_rx_total  = 0U;
    p_instance_ctrl->slave_rx_count  = 0U;
    p_instance_ctrl->p_slave_tx_buff = NULL;
    p_instance_ctrl->slave_tx_total  = 0U;
    p_instance_ctrl->slave_tx_count  = 0U;

    ret = RCar_I2C_Init(p_instance_ctrl);
    if (ret != 0)
    {
        p_instance_ctrl->open = 0U;
        return ret;
    }

    /* Slave mode still needs the clock/pin/ICFBSCR setup performed by
     * RCar_I2C_Init() above (mirrors Linux rcar_i2c_probe keeping clock init
     * common to both modes); only the ICSCR/ICSAR/ICSIER programming differs
     * between master and slave, done here. */
    if (p_cfg->slave_mode == true)
    {
        r_i2c_slave_enable(p_instance_ctrl);

        /* Register the shared ISR so slave IRQ events reach r_i2c_slave_irq()
         * via R_I2C_Irq_handler()/r_i2c_isr_handler(), the same dispatch path
         * master-mode DMA channels use. */
        R_I2C_SetInterruptCallback(p_cfg->channel, r_i2c_isr_handler, (void *)p_instance_ctrl);
    }

    I2C_DBG("[I2C-DBG] R_I2C_Open: ch=%d mode=%s addr=0x%02lX rate=%lu\r\n", (int)p_cfg->channel,
            (p_cfg->slave_mode == true) ? "SLAVE" : "MASTER", (unsigned long)p_cfg->slave,
            (unsigned long)p_cfg->rate);
    I2C_DBG_REGS("R_I2C_Open done", R_I2C_PRV_GetRegbase(p_cfg->channel));

    return 0;
}

int R_I2C_Close(i2c_master_ctrl_t * const p_ctrl)
{
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;

    /* Abort an in-progress transfer with this device only */
    i2c_abort_seq_master(p_instance_ctrl);

    if (p_instance_ctrl->slave_mode == true)
    {
        r_i2c_slave_disable(p_instance_ctrl);
        RCar_I2C_DisableGICInterrupt(p_instance_ctrl->p_cfg->channel);
    }

    /* The device is now considered closed */
    p_instance_ctrl->open = 0U;

    if (p_instance_ctrl->p_cfg != NULL)
    {
        RCar_I2C_Close(p_instance_ctrl);
    }

    return 0;
}

int R_I2C_SlaveBufferSet(i2c_master_ctrl_t * const p_ctrl,
                          uint8_t * const           p_rx_buff,
                          uint32_t const            rx_capacity,
                          uint8_t * const           p_tx_buff,
                          uint32_t const            tx_len)
{
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;

    p_instance_ctrl->p_slave_rx_buff = p_rx_buff;
    p_instance_ctrl->slave_rx_total  = rx_capacity;
    p_instance_ctrl->slave_rx_count  = 0U;

    p_instance_ctrl->p_slave_tx_buff = p_tx_buff;
    p_instance_ctrl->slave_tx_total  = tx_len;
    p_instance_ctrl->slave_tx_count  = 0U;

    return 0;
}

int R_I2C_Read(i2c_master_ctrl_t * const p_ctrl,
                         uint8_t * const           p_dest,
                         uint32_t const            bytes,
                         bool const                restart) 
{
    int result = -1;
    (void) restart; // unused parameter.
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;

    /* DMA selected by the configuration (the last 2 bytes are always read by PIO, so >= 3 bytes). */
    if ((p_instance_ctrl->p_cfg->dma_enable == true) && (p_instance_ctrl->slave_mode == false) && (bytes >= 3U))
    {
        return i2c_read_dma(p_ctrl, p_dest, bytes, I2C_DMA_TIMEOUT_MS, p_instance_ctrl->p_cfg->dma_irq);
    }

    return RCar_I2C_Read(p_instance_ctrl->p_cfg->channel, p_instance_ctrl->p_cfg->slave, p_dest, bytes);
}

int R_I2C_ReadRegMap(i2c_master_ctrl_t * const p_ctrl,
                    uint32_t const            slave_reg,
                    uint8_t * const           p_dest,
                    uint32_t const            bytes) 
{
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;
    if (p_instance_ctrl->p_cfg->dma_single == true)
    {
        p_instance_ctrl->read = true;
        p_instance_ctrl->dma_read_done = false;
        p_instance_ctrl->dma_final_phase_read = false;
    }

    return RCar_I2C_ReadRegMap(p_instance_ctrl, slave_reg, p_dest, bytes);
}

int R_I2C_Write(i2c_master_ctrl_t * const p_ctrl,
                uint8_t * const           p_src,
                uint32_t const            bytes,
                bool const                restart) 
{
    (void) restart;
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;

    /* DMA selected by the configuration (the first byte is always sent by PIO, so >= 2 bytes). */
    if ((p_instance_ctrl->p_cfg->dma_enable == true) && (p_instance_ctrl->slave_mode == false) && (bytes >= 2U))
    {
        return i2c_write_dma(p_ctrl, p_src, bytes, I2C_DMA_TIMEOUT_MS, p_instance_ctrl->p_cfg->dma_irq);
    }

    if (p_instance_ctrl->p_cfg->dma_single == true)
    {
        p_instance_ctrl->read = false;
        p_instance_ctrl->dma_write_done = false;
    }
    
    I2C_DBG("[I2C-DBG] R_I2C_Write: ch=%d slave=0x%02lX\r\n", (int)p_instance_ctrl->p_cfg->channel,
            (unsigned long)p_instance_ctrl->p_cfg->slave);
    I2C_DBG_FRAME("R_I2C_Write TX", p_src, bytes);
    I2C_DBG_REGS("R_I2C_Write before", R_I2C_PRV_GetRegbase(p_instance_ctrl->p_cfg->channel));
    {
        int wr_ret = (int)RCar_I2C_Write(p_instance_ctrl, p_src, bytes);
        I2C_DBG_REGS("R_I2C_Write after", R_I2C_PRV_GetRegbase(p_instance_ctrl->p_cfg->channel));
        return wr_ret;
    }
}

int R_I2C_Abort(i2c_master_ctrl_t * const p_ctrl) 
{
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;
    return i2c_abort_seq_master(p_instance_ctrl);
}

int R_I2C_SlaveAddressSet(i2c_master_ctrl_t * const    p_ctrl,
                        uint32_t const               slave,
                        i2c_master_addr_mode_t const addr_mode) 
{

    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;

    /* Sets the address of the slave device */
    p_instance_ctrl->slave = slave;

    /* Sets the mode of addressing */
    p_instance_ctrl->addr_mode = addr_mode;

    return 0;
}

int R_I2C_CallbackSet(i2c_master_ctrl_t * const          p_ctrl,
                    void (* p_callback) (i2c_master_callback_args_t *),
                    void const * const          p_context,
                    i2c_master_callback_args_t * const p_callback_memory) 
{

    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;
    p_instance_ctrl->p_callback        = p_callback;
    p_instance_ctrl->p_context         = p_context;
    p_instance_ctrl->p_callback_memory = p_callback_memory;

    /* Only enable interrupt if using DMA */
    if (p_instance_ctrl->p_cfg->dma_single == true) 
    {
        R_I2C_SetInterruptCallback(p_instance_ctrl->p_cfg->channel, r_i2c_isr_handler, (void *)p_context);
    }
    return 0;
}

int R_I2C_StatusGet(i2c_master_ctrl_t * const p_ctrl, i2c_master_status_t * p_status) 
{
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_ctrl;
    p_status->open = (I2C_OPEN == p_instance_ctrl->open);
    return 0;
}

/* Print the driver state and the registers of a channel (only when I2C_DEBUG is 1). */
void R_I2C_DebugDump(i2c_master_ctrl_t * const p_ctrl, const char *tag)
{
#if I2C_DEBUG
    i2c_instance_ctrl_t *p = (i2c_instance_ctrl_t *)p_ctrl;

    if ((p == NULL) || (p->p_cfg == NULL))
    {
        printf("[I2C-DBG] %s: ctrl not open\r\n", tag);
        return;
    }
    printf("[I2C-DBG] ---- %s: ch=%d %s addr=0x%02lX open=%d err=%d slave_rx=%lu/%lu slave_tx=%lu/%lu\r\n",
           tag, (int)p->p_cfg->channel, (p->slave_mode == true) ? "SLAVE" : "MASTER", (unsigned long)p->slave,
           (p->open == I2C_OPEN) ? 1 : 0, p->err ? 1 : 0,
           (unsigned long)p->slave_rx_count, (unsigned long)p->slave_rx_total,
           (unsigned long)p->slave_tx_count, (unsigned long)p->slave_tx_total);
    i2c_dbg_regs(tag, R_I2C_PRV_GetRegbase(p->p_cfg->channel));
#else
    (void)p_ctrl;
    (void)tag;
#endif
}

static int32_t loc_WaitMsrEvent(r_i2c_Unit_t Unit, uint32_t EventMask)
{
    uint32_t val;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);

    /* Ignore reserved bits */
    EventMask &= 0x7f;

    uint32_t guard = 5000000U; /* safety limit so we never spin forever */

    do {
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7F;

        /* Check if the master has received a NACK response */
        if ((val & R_I2C_MNR_BIT) != (uint32_t)0) {
            break;
        }
        if (guard-- == 0U) {
            printf("[I2C] TIMEOUT waiting ICMSR event 0x%02lX, ICMSR=0x%02lX\r\n",
                   (unsigned long)EventMask, (unsigned long)val);
            I2C_DBG_REGS("TIMEOUT", i2c_base_addr);
            return -1;
        }
    } while (!(val & EventMask));

    if ((val & (uint32_t)R_I2C_MNR_BIT) != 0U)
    {
        I2C_DBG_REGS("NACK received", i2c_base_addr);
    }

    return (val & (uint32_t)R_I2C_MNR_BIT) ? -1 : 0;
}

static int RCar_I2C_Init(i2c_instance_ctrl_t * p_instance_ctrl)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    int ret;

    uint32_t I2C_ClockRate = p_instance_ctrl->p_cfg->rate;
    switch (I2C_ClockRate)
    {
        case 100000:
            /* Set Clock Control register */
            mmio_write32(i2c_base_addr, R_I2C_ICCCR, 0xae);
            break;

        case 400000:
            /* Set Clock Control register */
            mmio_write32(i2c_base_addr, R_I2C_ICCCR, 0x1e);
            break;

        case 1000000:
            /* Configure variable-duty Fast-mode+ timing. */
            mmio_write32(i2c_base_addr, R_I2C_ICMPR, 0x15U); /* SMD  = 21 */
            mmio_write32(i2c_base_addr, R_I2C_ICHPR, 0x1EU); /* SCHD = 30 */
            mmio_write32(i2c_base_addr, R_I2C_ICLPR, 0x2BU); /* SCLD = 43 */

            /* Must be configured before ICCCR. */
            mmio_write32(i2c_base_addr, R_I2C_ICCCR2,
                        R_I2C_ICCCR2_FMPE_BIT |
                        R_I2C_ICCCR2_CDFD_BIT |
                        R_I2C_ICCCR2_HLSE_BIT |
                        R_I2C_ICCCR2_SME_BIT);

            /* CDF = 6, SCGD = 0 */
            mmio_write32(i2c_base_addr, R_I2C_ICCCR,
                        (6UL << R_I2C_ICCCR_CDF_POS));

            break;

        default:
            printf("Invalid I2C ClockRate\n");
            break;
    }

    /* Set First Bit Setup Cycle register (1st bit setup cycle = 17*Tcyc) */
    mmio_write32(i2c_base_addr, R_I2C_ICFBSCR, 0x0F);

    /* The DMAC channel is opened per transfer in rcar_i2c_dma_init(), because
     * the request ID depends on the direction (RX / TX). */

    return 0;
}

static uint32_t loc_ReadCommon(r_i2c_Unit_t Unit, uint32_t SlaveAddr,
                               uint8_t *Bytes, uint32_t NumBytes)
{
    (void)SlaveAddr;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    uint32_t val;
    uint32_t i;
    int r;

    /* Wait for the slave address to be transmitted*/
    r = loc_WaitMsrEvent(Unit, R_I2C_MAT_BIT);
    if (r < 0) {
	printf("[loc_ReadCommon] loc_WaitMsrEvent : Return value(r) is %d.(Wait for the slave address to be transmitted) Failed(0)\r\n",r);
        return 0;
    }

    if (NumBytes == (uint32_t)1) {
        /* If there is only 1 byte to receive, generate a STOP
         * condition after the byte has been received */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x8A);

        /* Clear ICMSR_MAT and ICMSR_MDR bits to resume transfer of
         * data */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7f;
        val &= (uint32_t)~(R_I2C_MAT_BIT | R_I2C_MDR_BIT);
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Wait for transfer to complete */
        r = loc_WaitMsrEvent(Unit, (uint32_t)R_I2C_MDR_BIT);
        if (r < 0) {
	    printf("[loc_ReadCommon] loc_WaitMsrEvent : Return value(r) is %d.(Wait for transfer to complete) Failed(0)\r\n",r);
            return -1;
        }

        /* Copy the byte into the buffer */
        Bytes[0] = mmio_read32(i2c_base_addr, R_I2C_ICRXD);
        
        /* Clear MDR */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & ICMSR_MASK;
        val &= ~(uint32_t)R_I2C_MDR_BIT;
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Wait MST */
        r = loc_WaitMsrEvent(Unit, R_I2C_MST_BIT);
        if (r < 0) 
        {
            return -1;
        }

        /* Clear MST */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & ICMSR_MASK;
        val &= ~(uint32_t)R_I2C_MST_BIT;
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        return 0;
    } else {

        /* Suspend data transfer */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x88);

        /* Clear ICMSR_MAT and ICMSR_MDR bits to resume transmission
         * of data */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7f;
        val &= (uint32_t)~(R_I2C_MAT_BIT | R_I2C_MDR_BIT);

        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Wait for Data Empty event */
        r = loc_WaitMsrEvent(Unit, R_I2C_MDR_BIT);
        if (r < 0) {
	    printf("[loc_ReadCommon] loc_WaitMsrEvent : Return value(r) is %d.(Wait for Data Empty event 1) Failed(0)\r\n",r);
            return -1;
        }

        /* Copy the first byte into the buffer */
        Bytes[0] = mmio_read32(i2c_base_addr, R_I2C_ICRXD);

        i = 1;
        while (i < (NumBytes - (uint32_t)1)) {
            /* Clear ICMSR_MDR bit */
            val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7f;
            val &= (uint32_t)~R_I2C_MDR_BIT;
            mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

            /* Wait for Data Empty event */
            r = loc_WaitMsrEvent(Unit, R_I2C_MDR_BIT);
            if (r < 0) {
		printf("[loc_ReadCommon] loc_WaitMsrEvent : Return value(r) is %d.(Wait for Data Empty event 2) Failed(%u)\r\n",r,i);
                return i;
            }

            /* Copy the next byte into the buffer */
            Bytes[i++] = mmio_read32(i2c_base_addr, R_I2C_ICRXD);
        }

        /* Generate a STOP condition after transmission */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x8A);

        /* Clear ICMSR_MDR bit */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7f;
        val &= (uint32_t)~R_I2C_MDR_BIT;
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Wait for transmission to complete */
        r = loc_WaitMsrEvent(Unit, R_I2C_MDR_BIT);
        if (r < 0) {
	    printf("[loc_ReadCommon] loc_WaitMsrEvent : Return value(r) is %d.(Wait for transmission to complete) Failed(%u)\r\n",r,i);
            return i;
        }

        /* Copy the last byte into the buffer */
        Bytes[i++] = mmio_read32(i2c_base_addr, R_I2C_ICRXD);

        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & ICMSR_MASK;
        val &= ~(uint32_t)R_I2C_MDR_BIT;
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Wait for transmission to complete */
        r = loc_WaitMsrEvent(Unit, R_I2C_MST_BIT);
        if (r < 0) {
            return -1;
        }

        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & ICMSR_MASK;
        val &= ~(uint32_t)R_I2C_MST_BIT; 
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        return 0;
    }
}

/*
 * Note: the slave address is 7 bits long, i.e. does not include the
 * direction bit.
 */
static uint32_t RCar_I2C_Write(i2c_instance_ctrl_t * p_instance_ctrl, uint8_t * Bytes,
                     uint32_t NumBytes)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uint32_t SlaveAddr = p_instance_ctrl->p_cfg->slave;
    p_instance_ctrl->p_buff = Bytes;
    p_instance_ctrl->total = NumBytes;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    uint32_t val;
    int r;

    /* Clear Master Status register */
    mmio_write32(i2c_base_addr, R_I2C_ICMSR, 0);

    /* Set Master Interrupt Enable register (MDEE=1, MATE=1)*/
    mmio_write32(i2c_base_addr, R_I2C_ICMIER, R_I2C_MDE_BIT | R_I2C_MAT_BIT);

    /* Set Master Address register (slave addr and write mode) */
    mmio_write32(i2c_base_addr, R_I2C_ICMAR, ((SlaveAddr << 1) & ICMAR_MASK_WRITE));

    /* Load the first byte into the shift register */
    mmio_write32(i2c_base_addr, R_I2C_ICTXD, Bytes[0]);

    do {
        val = mmio_read32(i2c_base_addr, R_I2C_ICMCR);
    } while ((val & R_I2C_FSDA_BIT) != (uint32_t)0);

    if (p_instance_ctrl->p_cfg->dma_single == true) 
    {
        if (rcar_i2c_dma_init(p_instance_ctrl) != 0)
        {
            printf("ERROR: DMA write initialization failed\n");
            return -1;
        }
        /* 1st byte is loaded to ICTXD register for sending to bus at next step */
        p_instance_ctrl->loaded = DMA_BUFFER_START_OFFSET;
        /* Set Master Control register (MDBS=1, MIE=1, ESG=1) */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x89);
        return 0;
    }

    else
    {
        /* Set Master Control register (MDBS=1, MIE=1, ESG=1) */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x89);

        /* Wait for the slave address to be transmitted*/
        r = loc_WaitMsrEvent(Unit, R_I2C_MAT_BIT);
        if (r < 0) {
            printf("[R_I2C_Write] loc_WaitMsrEvent : Return value(r) is %d.(Wait for the slave address to be transmitted) Failed(0)\r\n",r);
            return -1;
        }

        if (NumBytes == 1) {
            /* If there is only 1 byte to transmit, generate a STOP
            * condition after transmission */
            mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x8A);

            /* Clear ICMSR_MAT and ICMSR_MDE bits to resume transmission
            * of data */
            val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
            val &= ~(R_I2C_MAT_BIT | R_I2C_MDE_BIT);
            mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

            /* Wait for transmission to complete */
            r = loc_WaitMsrEvent(Unit, R_I2C_MST_BIT);
            if (r < 0) {
            printf("[R_I2C_Write] loc_WaitMsrEvent :Return value(r) is %d.(Wait for transmission to complete) Failed(0)\r\n",r);
                return -1;
            } else {
                val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & ICMSR_MASK;
                val &= ~(uint32_t)R_I2C_MST_BIT;
                mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);
                return 0;
            }
        } else {
            int i;

            /* Clear ESG bit in ICMCR reg */
            mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x88);

            /* Clear ICMSR_MAT and ICMSR_MDE bits to resume transmission
            * of data */
            val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
            val &= ~(R_I2C_MAT_BIT | R_I2C_MDE_BIT);
            mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

            /* Wait for Data Empty event */
            r = loc_WaitMsrEvent(Unit, R_I2C_MDE_BIT);
            if (r < 0) {
            printf("[R_I2C_Write] loc_WaitMsrEvent : Return value(r) is %d.(Wait for Data Empty event 1) Failed(0)\r\n",r);
                return -1;
            }

            i = 1;
            while (i < NumBytes) {
                /* Load the next byte into the shift register */
                mmio_write32(i2c_base_addr, R_I2C_ICTXD, Bytes[i++]);

                /* Clear ICMSR_MDE bit */
                val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
                val &= ~R_I2C_MDE_BIT;
                mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

                /* Wait for Data Empty event */
                r = loc_WaitMsrEvent(Unit, R_I2C_MDE_BIT);
                if (r < 0) {
            printf("[R_I2C_Write] loc_WaitMsrEvent : Return value(r) is %d.(Wait for Data Empty event 2) Failed(%u)\r\n",r,--i);
                    return --i;
                }
            }

            /* Generate a STOP condition after transmission */
            mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x8A);

            /* Clear ICMSR_MDE bit */
            val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
            val &= ~R_I2C_MDE_BIT;
            mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

            /* Wait for transmission to complete */
            r = loc_WaitMsrEvent(Unit, R_I2C_MST_BIT);
            if (r < 0) {
            printf("[R_I2C_Write] loc_WaitMsrEvent : Return value(r) is %d.(Wait for transmission to complete) Failed(%u)\r\n",r,--i);
                return --i;
            } else {
                val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & ICMSR_MASK;
                val &= ~(uint32_t)R_I2C_MST_BIT;
                mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);
                return 0;
            }
        }
    }
}

// Read from slave at specified register offset
static uint32_t RCar_I2C_ReadRegMap(i2c_instance_ctrl_t * p_instance_ctrl, uint32_t SlaveReg,
                          uint8_t *Bytes, uint32_t NumBytes)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uint32_t SlaveAddr = p_instance_ctrl->p_cfg->slave;
    p_instance_ctrl->p_buff = Bytes;
    p_instance_ctrl->total = NumBytes;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    uint32_t val;
    int r;

    /* Clear Master Status register */
    mmio_write32(i2c_base_addr, R_I2C_ICMSR, 0);

    /* Set Master Interrupt Enable register (MDEE=1, MATE=1)*/
    mmio_write32(i2c_base_addr, R_I2C_ICMIER, R_I2C_MDE_BIT
                         | R_I2C_MDR_BIT | R_I2C_MAT_BIT);

    /* Set Master Address register (slave addr + 0x00 write mode) */
    mmio_write32(i2c_base_addr, R_I2C_ICMAR, (SlaveAddr << 1) & ICMAR_MASK_WRITE);

    /* Load the slave register address into the shift register */
    mmio_write32(i2c_base_addr, R_I2C_ICTXD, SlaveReg);

    do {
        val = mmio_read32(i2c_base_addr, R_I2C_ICMCR);
    } while ((val & R_I2C_FSDA_BIT) != (uint32_t)0);
    
    if (p_instance_ctrl->p_cfg->dma_single == true) 
    {
        if (rcar_i2c_dma_init(p_instance_ctrl) != 0)
        {
            printf("ERROR: DMA read initialization failed\n");
            return -1;
        }
        /* Set Master Control register (MDBS=1, MIE=1, ESG=1) */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x89);
        return 0;
    }

    else
    {
        /* Set Master Control register (MDBS=1, MIE=1, ESG=1) */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x89);
        
        /* Wait for the slave address to be transmitted */
        r = loc_WaitMsrEvent(Unit, R_I2C_MAT_BIT);
        if (r < 0) {
        printf("[R_I2C_ReadRegMap] loc_WaitMsrEvent : Return value(r) is %d.(Wait for the slave address to be transmitted) Failed(0)\r\n",r);
            return -1;
        }
        /* Clear ESG bit in ICMCR reg */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, (uint32_t)0x88);

        /* Resume transmission (slave reg address) */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7f;
        val &= (uint32_t)~(R_I2C_MAT_BIT | R_I2C_MDE_BIT);
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);
        /* Wait for the slave register address to be transmitted */
        r = loc_WaitMsrEvent(Unit, R_I2C_MDE_BIT);
        if (r < 0) {
        printf("[R_I2C_ReadRegMap] loc_WaitMsrEvent : Return value(r) is %d.(Wait for the slave register address to be transmitted) Failed(0)\r\n",r);
            return -1;
        }
        /* Change from Write mode to Read mode */
        /* Set Master Address register (slave addr + 0x01 read mode) */
        mmio_write32(i2c_base_addr, R_I2C_ICMAR, ((SlaveAddr << 1) | (uint32_t)0x01) & ICMAR_MASK_READ);

        /* Set again the ESG bit in ICMCR, because we want a repeated
        * START condition on the bus when the data tranfer is resumed */
        /* Set Master Control register (MDBS=1, MIE=1, ESG=1) */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, (uint32_t)0x89);

        /* Clear ICMSR_MDE bits to resume transmission of data */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7f;
        val &= (uint32_t)~R_I2C_MDE_BIT;
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        return loc_ReadCommon(Unit, SlaveAddr, Bytes, NumBytes);
    }
}

// Read from slave at default offset 0x00
static uint32_t RCar_I2C_Read(r_i2c_Unit_t Unit, uint32_t SlaveAddr, uint8_t *Bytes, uint32_t NumBytes)
{
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    uint32_t val;

    /* Clear Master Status register */
    mmio_write32(i2c_base_addr, R_I2C_ICMSR, 0);

    /* Set Master Interrupt Enable register (MDRE=1, MATE=1)*/
    mmio_write32(i2c_base_addr, R_I2C_ICMIER, R_I2C_MDR_BIT | R_I2C_MAT_BIT);

    /* Set Master Address register (slave addr + 0x01 read mode) */
    mmio_write32(i2c_base_addr, R_I2C_ICMAR, ((SlaveAddr << 1) + 1) & ICMAR_MASK_READ);

    do {
        val = mmio_read32(i2c_base_addr, R_I2C_ICMCR);
    } while ((val & R_I2C_FSDA_BIT) != 0U);

    /* Set Master Control register (MDBS=1, MIE=1, ESG=1) */
    mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x89);

    return loc_ReadCommon(Unit, SlaveAddr, Bytes, NumBytes);
}

static int RCar_I2C_Close(i2c_instance_ctrl_t *p_instance_ctrl)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    
    mmio_write32(i2c_base_addr, R_I2C_ICMSR, 0);
    mmio_write32(i2c_base_addr, R_I2C_ICMIER, 0);
    mmio_write32(i2c_base_addr, R_I2C_ICMCR, ICMCR_CLEAR);

    if (p_instance_ctrl->p_cfg->dma_single == true)
    {
        if (p_instance_ctrl->dmac_is_open)
        {
            (void)R_DMAC_Close(I2C_DMAC_ID(p_instance_ctrl));
            p_instance_ctrl->dmac_is_open = false;
        }

        /* Disable GIC interrupt */
        RCar_I2C_DisableGICInterrupt(Unit);
    }

    return 0;
}

static void rcar_i2c_dma_callback(dmac_event_t event, void *p_context)
{
    (void)event;
    if (!p_context) {
        printf("Error: Invalid context callback DMA\n");
        return;
    }
    
    i2c_instance_ctrl_t *p_instance_ctrl = (i2c_instance_ctrl_t *)p_context;
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;

    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    /* Disable DMA transmission */
    mmio_write32(i2c_base_addr, R_I2C_ICDMAER, 0); 

    if (p_instance_ctrl->read == false)
    {
        p_instance_ctrl->loaded = p_instance_ctrl->total;
    }
    return;
}

static dmac_request_t rcar_dma_request_id(r_i2c_Unit_t Unit, bool is_read)
{
    static const dmac_request_t rx_ids[] =
    {
        DMAC_REQUEST_I2C0_MST_RX, DMAC_REQUEST_I2C1_MST_RX, DMAC_REQUEST_I2C2_MST_RX,
        DMAC_REQUEST_I2C3_MST_RX, DMAC_REQUEST_I2C4_MST_RX, DMAC_REQUEST_I2C5_MST_RX
    };
    static const dmac_request_t tx_ids[] =
    {
        DMAC_REQUEST_I2C0_MST_TX, DMAC_REQUEST_I2C1_MST_TX, DMAC_REQUEST_I2C2_MST_TX,
        DMAC_REQUEST_I2C3_MST_TX, DMAC_REQUEST_I2C4_MST_TX, DMAC_REQUEST_I2C5_MST_TX
    };

    if ((uint32_t)Unit < (sizeof(rx_ids) / sizeof(rx_ids[0])))
    {
        return is_read ? rx_ids[Unit] : tx_ids[Unit];
    }

    printf("ERROR: I2C channel %d does not support DMA currently\n", Unit);
    return DMAC_REQUEST_MAX;
}

static int rcar_i2c_dma_init(i2c_instance_ctrl_t * p_instance_ctrl)
{
    volatile bool is_read = p_instance_ctrl->read;
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    uint8_t *buf;
    uint32_t len;
    int ret;

    if (is_read) 
    {
        /* Read mode
         * The last two bytes needs to be fetched using PIO in
         * order for the STOP phase to work.
         */
        buf = p_instance_ctrl->p_buff;
        len = p_instance_ctrl->total - 2;
    } 
    else 
    {
        /* Write mode
         * First byte in message was sent using PIO.
         */
        buf = p_instance_ctrl->p_buff + 1;
        len = p_instance_ctrl->total - 1;
    }

    if (len <= 0)
    {
        printf("ERROR: Data length is too small to use DMA.\n");
        return -1;
    }

    dmac_request_t request = rcar_dma_request_id(Unit, is_read);
    if (request == DMAC_REQUEST_MAX)
    {
        return -1;
    }

    /* (Re)open the channel when the direction (request) changed. */
    if (p_instance_ctrl->dmac_is_open && (p_instance_ctrl->dmac_request != request))
    {
        (void)R_DMAC_Close(I2C_DMAC_ID(p_instance_ctrl));
        p_instance_ctrl->dmac_is_open = false;
    }
    if (!p_instance_ctrl->dmac_is_open)
    {
        dmac_cfg_t dmac_cfg;

        memset(&dmac_cfg, 0, sizeof(dmac_cfg));
        dmac_cfg.request    = request;
        dmac_cfg.p_callback = rcar_i2c_dma_callback;
        dmac_cfg.p_context  = p_instance_ctrl;
        ret = R_DMAC_Open(I2C_DMAC_ID(p_instance_ctrl), &dmac_cfg);
        if (ret != DMAC_SUCCESS)
        {
            printf("ERROR: R_DMAC_Open failed (%d)\n", ret);
            return -1;
        }
        p_instance_ctrl->dmac_is_open = true;
        p_instance_ctrl->dmac_request = request;
    }

    dmac_transfer_t *xfer = &p_instance_ctrl->dma_transfer;
    xfer->src      = is_read ? (i2c_base_addr + R_I2C_ICRXD) : (uintptr_t)buf;
    xfer->dst      = is_read ? (uintptr_t)buf : (i2c_base_addr + R_I2C_ICTXD);
    xfer->count    = len;
    xfer->unit     = DMAC_UNIT_1BYTE;
    xfer->src_mode = is_read ? DMAC_ADDR_FIXED : DMAC_ADDR_INCREMENT;
    xfer->dst_mode = is_read ? DMAC_ADDR_INCREMENT : DMAC_ADDR_FIXED;

    return 0;
}

static void rcar_i2c_irq_recv(i2c_instance_ctrl_t *p_instance_ctrl, uint32_t msr)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    volatile bool read_done = p_instance_ctrl->dma_read_done;
    volatile bool final_phase_read = p_instance_ctrl->dma_final_phase_read;

    if ((msr & R_I2C_MAT_BIT) == R_I2C_MAT_BIT && (msr & R_I2C_MDR_BIT) == R_I2C_MDR_BIT)
    {
        /* Clear ESG */
        uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMCR) & 0xff;
        val &= ~R_I2C_ESG_BIT;   
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, val);

        /* Enable DMA transmit mode */
        mmio_write32(i2c_base_addr, R_I2C_ICDMAER, 0x02); 
        
        /* Clear MAT and MDR */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
        val &= ~R_I2C_MAT_BIT;  
        val &= ~R_I2C_MDR_BIT;  
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Enable DMAC for receive mode */
        (void)R_DMAC_Transfer(I2C_DMAC_ID(p_instance_ctrl), &p_instance_ctrl->dma_transfer);
        return;
    }

    else if (final_phase_read == false && read_done == false)
    {
        /* Make STOP condition */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x8A);
        
        /* Read ICRXD to get the next-to-last-byte and save it to buffer */
        p_instance_ctrl->p_buff[p_instance_ctrl->total - 2] = mmio_read32(i2c_base_addr, R_I2C_ICRXD) & (uint32_t)0xff;  

        /* Clear MDR */
        uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
        val &= ~R_I2C_MDR_BIT;  
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Next time interrupt will be the last byte for reading */
        p_instance_ctrl->dma_final_phase_read = true;
        return;
    }

    else if (final_phase_read == true && read_done == false)
    {
        /* Read ICRXD to get the last byte and save it to buffer */
        p_instance_ctrl->p_buff[p_instance_ctrl->total - 1] = mmio_read32(i2c_base_addr, R_I2C_ICRXD) & (uint32_t)0xff;
        
        /* Clear MDR */
        uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
        val &= ~R_I2C_MDR_BIT;   
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        /* Enable MST interrupt for getting ICMSR.MST = 1 event */
        val = mmio_read32(i2c_base_addr, R_I2C_ICMIER) & 0x7f;
        val |= R_I2C_MST_BIT;   
        mmio_write32(i2c_base_addr, R_I2C_ICMIER, val);

        p_instance_ctrl->dma_read_done = true;
        return;
    }

    else if (read_done == true)
    {
        /* Disable all interrupt I2C */
        mmio_write32(i2c_base_addr, R_I2C_ICMIER, 0);
        
        /* Clear MST */
        uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
        val &= ~R_I2C_MST_BIT; 
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

        if (p_instance_ctrl->p_callback != NULL) 
        {
            i2c_master_callback_args_t args = 
            {
                .event = I2C_MASTER_EVENT_RX_COMPLETE,
                .p_context = p_instance_ctrl->p_context /* p_context is &g_i2c_device_ctrl_x */
            };
            p_instance_ctrl->p_callback(&args);
        }

        return;
    }
}

static void rcar_i2c_irq_send(i2c_instance_ctrl_t *p_instance_ctrl, uint32_t msr)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    volatile bool read = p_instance_ctrl->read;
    volatile bool write_done = p_instance_ctrl->dma_write_done;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);

    /* Handle both Read & Write */
    if ((msr & R_I2C_MAT_BIT) == R_I2C_MAT_BIT) 
    {
        /* Clear ESG */
        mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x88);
        
        /* Clear MAT, MDE */
        uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
        val &= ~R_I2C_MAT_BIT;
        val &= ~R_I2C_MDE_BIT; 
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);
        return; 
    }

    /* Read handle */
    if (read == true)
    {
        if ((msr & R_I2C_MDE_BIT) == R_I2C_MDE_BIT)
        {
            /* Change from Write mode to Read mode */
            /* Set Master Address register (slave addr + 0x01 read mode) */
            mmio_write32(i2c_base_addr, R_I2C_ICMAR, ((p_instance_ctrl->p_cfg->slave << 1) | 0x01) & ICMAR_MASK_READ);

            /* Set again the ESG bit in ICMCR, because we want a repeated
            * START condition on the bus when the data tranfer is resumed */
            /* Set Master Control register (MDBS=1, MIE=1, ESG=1) */
            mmio_write32(i2c_base_addr, R_I2C_ICMCR, 0x89);

            /* Clear ICMSR_MDE bits to resume transmission of data */
            uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
            val &= ~R_I2C_MDE_BIT;
            mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);
            return;
        }
    }

    /* Write handle */
    else
    {
        if (p_instance_ctrl->loaded == DMA_BUFFER_START_OFFSET)
        {
            /* Setting DMA */
            mmio_write32(i2c_base_addr, R_I2C_ICDMAER, R_I2C_TMDMAE);
            (void)R_DMAC_Transfer(I2C_DMAC_ID(p_instance_ctrl), &p_instance_ctrl->dma_transfer);
            return;
        }

        else if (p_instance_ctrl->loaded >= p_instance_ctrl->total && write_done == false) 
        {
            /* Clear MDE */
            mmio_write32(i2c_base_addr, R_I2C_ICMCR, (uint32_t)0x8A);
            uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
            val &= ~R_I2C_MDE_BIT; 
            mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

            p_instance_ctrl->dma_write_done = true;
            /* Enable MST interrupt */
            val = mmio_read32(i2c_base_addr, R_I2C_ICMIER) & 0xff;
            val |= R_I2C_MST_BIT;
            mmio_write32(i2c_base_addr, R_I2C_ICMIER, val);
            return;
        }

        else if (write_done == true)
        {
            /* Clear MST */
            uint32_t val = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & 0x7f;
            val &= ~R_I2C_MST_BIT;
            mmio_write32(i2c_base_addr, R_I2C_ICMSR, val);

            /* Disable all I2C interrupt */
            mmio_write32(i2c_base_addr, R_I2C_ICMIER, 0);
            
            if (p_instance_ctrl->p_callback != NULL) 
            {
                i2c_master_callback_args_t args = 
                {
                    .event = I2C_MASTER_EVENT_TX_COMPLETE,
                    .p_context = p_instance_ctrl->p_context /* p_context is &g_i2c_device_ctrl_x */
                };
                p_instance_ctrl->p_callback(&args);
            }
            return;
        }
    }
}

static int R_I2C_SetInterruptCallback(r_i2c_Unit_t Unit, IrqHandlerFn handler, void *ctx)
{
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    uint32_t int_id = INTID_I2C_CH(Unit);

    /* Set Handler for Irq */
    Irq_SetupEntry(int_id, handler, ctx);

    /* Set priority for Irq */
    Irq_SetPriority(int_id, IPRIORITY(3));

    /* Enable Irq */
    Irq_Enable(int_id);

    return 0;
}

static int RCar_I2C_DisableGICInterrupt(r_i2c_Unit_t Unit)
{
    uint32_t int_id = INTID_I2C_CH(Unit);

    /* Disable Irq */
    Irq_Disable(int_id);

    return 0;
}

static int R_I2C_Irq_handler(i2c_instance_ctrl_t * p_instance_ctrl)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    static uint32_t msr;
    uint32_t val = 0;

    /* Only handle interrupts that are currently enabled */
    msr = mmio_read32(i2c_base_addr, R_I2C_ICMSR) & (uint32_t)0x7f;
    msr &= mmio_read32(i2c_base_addr, R_I2C_ICMIER);

    if (msr == 0)
    {
        /* No master-mode event pending. For a channel configured in slave
         * mode this IRQ must be a slave-mode event (SAR/SSR/SDR/SDE);
         * dispatch there instead and leave the existing master-mode
         * dispatch below completely undisturbed for master-configured
         * channels. */
        if (p_instance_ctrl->slave_mode == true)
        {
            r_i2c_slave_irq(p_instance_ctrl);
        }
        return 0;
    }

    if (val == 0) {
        val = mmio_read32(i2c_base_addr, R_I2C_ICMAR) & (uint32_t)0x1;
    }

    if ((msr & R_I2C_MAL_BIT) != 0) {
        /* Arbitration lost */
        printf("ERROR: I2C arbitration lost - auto STOP\n");
        mmio_write32(i2c_base_addr, R_I2C_ICMIER, 0);
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, 0);
    }

    if ((msr & R_I2C_MNR_BIT) != 0) {
        /* HW automatically sends STOP after received NACK */
        printf("ERROR: I2C NACK received - auto STOP\n");
        mmio_write32(i2c_base_addr, R_I2C_ICMIER, R_I2C_MST_BIT);
        mmio_write32(i2c_base_addr, R_I2C_ICMIER, 0);
        mmio_write32(i2c_base_addr, R_I2C_ICMSR, 0);
    }

    if (val != 0) {
        rcar_i2c_irq_recv(p_instance_ctrl, msr);
    } else {
        rcar_i2c_irq_send(p_instance_ctrl, msr);
    }

    return 0;
}

/*
 * r_i2c_slave_enable() - equivalent of Linux rcar_reg_slave().
 *
 * Programs this channel's own address into ICSAR, clears any stale ICSSR
 * status, enables only the SAR (address match) slave event in ICSIER, and
 * puts the slave state machine into slave mode via ICSCR (SIE | SDBS).
 *
 * SDBS/MDBS note: SDBS (slave data buffer select) and MDBS (master data
 * buffer select, used by the existing master-mode code via the 0x89/0x8A/
 * 0x88/0x8A values written to ICMCR) both select non-FIFO single-byte buffer
 * mode for their respective state machines. They are independent bits in
 * different registers (ICSCR vs ICMCR) and do not need to be mirrored
 * against each other; setting SDBS here does not disturb MDBS in ICMCR.
 */
static void r_i2c_slave_enable(i2c_instance_ctrl_t *p_instance_ctrl)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);

    /* Set our own slave address (7-bit, no direction bit) */
    mmio_write32(i2c_base_addr, R_I2C_ICSAR, p_instance_ctrl->p_cfg->slave & 
                                            R_I2C_ICSAR_SADD0_MASK);

    /* Clear any stale slave status */
    mmio_write32(i2c_base_addr, R_I2C_ICSSR, 0);

    /* Enable only SAR (address match) for now; SSR/SDR/SDE get enabled
     * dynamically from r_i2c_slave_irq() once a transaction starts, mirroring
     * rcar_reg_slave()'s ICSIER = SAR-only initial state. */
    mmio_write32(i2c_base_addr, R_I2C_ICSIER, R_I2C_ICSIER_SARE_BIT);

    /* Enable the slave interface (SIE) in non-FIFO/single-byte buffer mode
     * (SDBS), matching rcar_reg_slave()'s ICSCR = SIE | SDBS. */
    mmio_write32(i2c_base_addr, R_I2C_ICSCR, R_I2C_ICSCR_SIE_BIT | R_I2C_ICSCR_SDBS_BIT);
}

/*
 * r_i2c_slave_disable() - equivalent of Linux rcar_unreg_slave().
 *
 * Disables all slave IRQ sources, restores ICSCR to its inert SDBS-only
 * state, and clears our own address out of ICSAR.
 */
static void r_i2c_slave_disable(i2c_instance_ctrl_t *p_instance_ctrl)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);

    /* Disable all slave IRQ sources */
    mmio_write32(i2c_base_addr, R_I2C_ICSIER, 0);

    /* Back to SDBS-only (slave interface disabled, buffer mode unchanged) */
    mmio_write32(i2c_base_addr, R_I2C_ICSCR, R_I2C_SDBS);

    /* Clear our own address */
    mmio_write32(i2c_base_addr, R_I2C_ICSAR, 0);
}

/*
 * r_i2c_slave_irq() - equivalent of Linux rcar_i2c_slave_irq().
 *
 * Reads ICSSR masked by the currently-enabled ICSIER bits and handles, in
 * priority order, SAR -> SSR -> SDR -> SDE, exactly mirroring the real IP's
 * event priority used by the Linux driver. Each handled bit is acked with a
 * read-ICSSR/clear-just-that-bit/write-back idiom, matching the existing
 * master-mode ICMSR ack idiom used elsewhere in this file (see
 * rcar_i2c_irq_recv/rcar_i2c_irq_send and loc_ReadCommon), so that any other
 * legitimately-pending bits are preserved rather than clobbered.
 */
static void r_i2c_slave_irq(i2c_instance_ctrl_t *p_instance_ctrl)
{
    r_i2c_Unit_t Unit = p_instance_ctrl->p_cfg->channel;
    uintptr_t i2c_base_addr = I2C_BASE_ADDR(Unit);
    uint32_t ssr;
    uint32_t val;
    uint8_t byte;

    /* STM is a direction status bit that accompanies SAR; it is not gated
     * by its own ICSIER enable bit the way SDR/SDE/SSR are; ANDing the raw
     * status with ICSIER (which only ever has SAR enabled at this point)
     * would incorrectly mask STM out and make every transaction look like
     * a master-write. Read ICSSR raw (masked only by the fixed bit mask)
     * and let the handling below decide what is relevant. */
    ssr = mmio_read32(i2c_base_addr, R_I2C_ICSSR) & ICSSR_MASK;
    I2C_DBG_IRQ("[I2C-DBG] slave IRQ ch=%d ICSSR=0x%02lX rx=%lu tx=%lu\r\n", (int)Unit, (unsigned long)ssr,
            (unsigned long)p_instance_ctrl->slave_rx_count, (unsigned long)p_instance_ctrl->slave_tx_count);

    if ((ssr & R_I2C_SAR) != 0)
    {
        /* Address matched: reset our RX/TX byte indices for this
         * transaction. Direction is indicated by STM (master wants to read
         * from us). */
        p_instance_ctrl->slave_rx_count = 0U;
        p_instance_ctrl->slave_tx_count = 0U;

        if ((ssr & R_I2C_STM) != 0)
        {
            /* Master is about to read from us: enable SDE (data-empty, we
             * must supply the next TX byte) in addition to SSR, and notify
             * the application that a read was requested so it can refresh
             * its TX buffer via R_I2C_SlaveBufferSet() if desired. */
            val = mmio_read32(i2c_base_addr, R_I2C_ICSIER) & ICSSR_MASK;
            val |= (R_I2C_SDE | R_I2C_SSR);
            mmio_write32(i2c_base_addr, R_I2C_ICSIER, val);

            if (p_instance_ctrl->p_callback != NULL)
            {
                i2c_master_callback_args_t args =
                {
                    .event     = I2C_SLAVE_EVENT_READ_REQUESTED,
                    .p_context = p_instance_ctrl->p_context
                };
                p_instance_ctrl->p_callback(&args);
            }

            /* The hardware clocks out the first data byte as part of
             * acking the address phase itself; it does not wait for a
             * separate SDE event before that first byte. ICTXD must
             * therefore already hold the first TX byte by the time we ack
             * SAR below, or the slave will stretch/NACK and the master's
             * address phase (MAT) never completes. */
            if ((p_instance_ctrl->p_slave_tx_buff != NULL) &&
                (p_instance_ctrl->slave_tx_count < p_instance_ctrl->slave_tx_total))
            {
                mmio_write32(i2c_base_addr, R_I2C_ICTXD,
                                      p_instance_ctrl->p_slave_tx_buff[p_instance_ctrl->slave_tx_count]);
            }
            else
            {
                mmio_write32(i2c_base_addr, R_I2C_ICTXD, 0xFFU);
            }
            p_instance_ctrl->slave_tx_count++;
        }
        else
        {
            /* Master is about to write to us: enable SDR (data received)
             * and SSR (stop received). */
            val = mmio_read32(i2c_base_addr, R_I2C_ICSIER) & ICSSR_MASK;
            val |= (R_I2C_SDR | R_I2C_SSR);
            mmio_write32(i2c_base_addr, R_I2C_ICSIER, val);
        }

        /* Ack SAR only, preserving any other pending bits */
        val = mmio_read32(i2c_base_addr, R_I2C_ICSSR) & ICSSR_MASK;
        val &= (uint32_t)~R_I2C_SAR;
        mmio_write32(i2c_base_addr, R_I2C_ICSSR, val);
    }

    if ((ssr & R_I2C_SSR) != 0)
    {
        /* STOP received: transaction with us as slave is complete. */
        val = mmio_read32(i2c_base_addr, R_I2C_ICSSR) & ICSSR_MASK;
        val &= (uint32_t)~R_I2C_SSR;
        mmio_write32(i2c_base_addr, R_I2C_ICSSR, val);

        /* Re-arm for the next transaction: disable SDR/SDE/SSR, keep SAR
         * enabled so the next address match is still caught (mirrors the
         * ICSIER = SAR-only idle state set up by r_i2c_slave_enable()). */
        mmio_write32(i2c_base_addr, R_I2C_ICSIER, R_I2C_SAR);

        if (p_instance_ctrl->p_callback != NULL)
        {
            i2c_master_callback_args_t args =
            {
                .event     = I2C_SLAVE_EVENT_STOP,
                .p_context = p_instance_ctrl->p_context
            };
            p_instance_ctrl->p_callback(&args);
        }
    }

    if ((ssr & R_I2C_SDR) != 0)
    {
        /* A byte is available: read it into the RX buffer if there is
         * room, then ack SDR. */
        byte = (uint8_t)(mmio_read32(i2c_base_addr, R_I2C_ICRXD) & 0xFFUL);

        if ((p_instance_ctrl->p_slave_rx_buff != NULL) &&
            (p_instance_ctrl->slave_rx_count < p_instance_ctrl->slave_rx_total))
        {
            p_instance_ctrl->p_slave_rx_buff[p_instance_ctrl->slave_rx_count] = byte;
        }
        p_instance_ctrl->slave_rx_count++;

        val = mmio_read32(i2c_base_addr, R_I2C_ICSSR) & ICSSR_MASK;
        val &= (uint32_t)~R_I2C_SDR;
        mmio_write32(i2c_base_addr, R_I2C_ICSSR, val);

        if (p_instance_ctrl->p_callback != NULL)
        {
            i2c_master_callback_args_t args =
            {
                .event     = I2C_SLAVE_EVENT_WRITE_RECEIVED,
                .p_context = p_instance_ctrl->p_context
            };
            p_instance_ctrl->p_callback(&args);
        }
    }

    if ((ssr & R_I2C_SDE) != 0)
    {
        /* Master wants the next TX byte. Supply it from the TX buffer, or a
         * dummy 0xFF if we have run out (matches Linux driver behavior of
         * sending 0xff when there is no more data to give). */
        if ((p_instance_ctrl->p_slave_tx_buff != NULL) &&
            (p_instance_ctrl->slave_tx_count < p_instance_ctrl->slave_tx_total))
        {
            byte = p_instance_ctrl->p_slave_tx_buff[p_instance_ctrl->slave_tx_count];
        }
        else
        {
            byte = 0xFFU;
        }
        p_instance_ctrl->slave_tx_count++;

        mmio_write32(i2c_base_addr, R_I2C_ICTXD, byte);

        val = mmio_read32(i2c_base_addr, R_I2C_ICSSR) & ICSSR_MASK;
        val &= (uint32_t)~R_I2C_SDE;
        mmio_write32(i2c_base_addr, R_I2C_ICSSR, val);
    }
}

static int i2c_abort_seq_master (i2c_instance_ctrl_t * const p_instance_ctrl) {
    // Todo: Implement later.
    (void) p_instance_ctrl;
    return 0;
}

static void r_i2c_isr_handler(void * const p_context)
{
    i2c_instance_ctrl_t * p_instance_ctrl = (i2c_instance_ctrl_t *) p_context;

    // Call to HAL driver to process data.
    R_I2C_Irq_handler(p_instance_ctrl);

    // if (p_instance_ctrl->p_callback != NULL) {
    //     p_instance_ctrl->p_callback(p_context);
    // }
}

/***********************************************************************************************************************
 * DMA transfer paths of R_I2C_Write() / R_I2C_Read() (cfg.dma_enable). The I2C interrupt is not used.
 * The DMAC channel (cfg->dmac_instance / cfg->dmac_channel) is opened and closed inside each call.
 **********************************************************************************************************************/

/* Context of the DMAC callback in interrupt mode. */
typedef struct
{
    SemaphoreHandle_t sem;
    volatile bool     err;
} i2c_dma_irq_t;

/* DMAC callback (interrupt mode): wake up the task waiting in i2c_dma_wait(). */
static void i2c_dma_irq_cb(dmac_event_t event, void *p_context)
{
    i2c_dma_irq_t *p_irq = (i2c_dma_irq_t *)p_context;
    BaseType_t woken = pdFALSE;

    if (event != DMAC_EVENT_TRANSFER_END)
    {
        p_irq->err = true;
    }
    (void)xSemaphoreGiveFromISR(p_irq->sem, &woken);
    portYIELD_FROM_ISR(woken);
}

/* Wait until the DMAC has moved all data: by semaphore (interrupt mode, p_irq != NULL) or by polling. */
static int i2c_dma_wait(dmac_id_t id, i2c_dma_irq_t *p_irq, uint32_t timeout_ms)
{
    if (p_irq != NULL)
    {
        if (xSemaphoreTake(p_irq->sem, pdMS_TO_TICKS(timeout_ms)) != pdTRUE)
        {
            return -1;
        }
        return p_irq->err ? -1 : 0;
    }
    else
    {
        TickType_t start = xTaskGetTickCount();
        TickType_t timeout_ticks = pdMS_TO_TICKS(timeout_ms);

        while (!R_DMAC_IsComplete(id))
        {
            if ((xTaskGetTickCount() - start) > timeout_ticks)
            {
                return -1;
            }
        }
        return 0;
    }
}

/* Open the DMAC channel. With use_irq the channel interrupt + callback are used, else polling. */
static int i2c_dma_start(i2c_instance_ctrl_t *p_instance_ctrl, dmac_id_t *p_id, bool is_read,
                         bool use_irq, i2c_dma_irq_t *p_irq)
{
    dmac_cfg_t dmac_cfg;
    dmac_request_t request = rcar_dma_request_id(p_instance_ctrl->p_cfg->channel, is_read);

    if (request == DMAC_REQUEST_MAX)
    {
        return -1;
    }

    p_irq->sem = NULL;
    p_irq->err = false;
    if (use_irq)
    {
        p_irq->sem = xSemaphoreCreateBinary();
        if (p_irq->sem == NULL)
        {
            return -1;
        }
    }

    *p_id = I2C_DMAC_ID(p_instance_ctrl);
    memset(&dmac_cfg, 0, sizeof(dmac_cfg));
    dmac_cfg.request    = request;
    dmac_cfg.p_callback = use_irq ? i2c_dma_irq_cb : NULL;
    dmac_cfg.p_context  = p_irq;

    if (R_DMAC_Open(*p_id, &dmac_cfg) != DMAC_SUCCESS)
    {
        if (p_irq->sem != NULL)
        {
            vSemaphoreDelete(p_irq->sem);
            p_irq->sem = NULL;
        }
        return -1;
    }
    return 0;
}

static void i2c_dma_stop(dmac_id_t id, i2c_dma_irq_t *p_irq)
{
    (void)R_DMAC_Close(id);     /* also removes the DMAC interrupt before the context goes away */
    if (p_irq->sem != NULL)
    {
        vSemaphoreDelete(p_irq->sem);
        p_irq->sem = NULL;
    }
}

/*
 * Master write using DMA. The first byte is sent by PIO, the remaining
 * (bytes - 1) bytes are written to ICTXD by the DMAC. Needs bytes >= 2.
 * The buffer should be cache line aligned.
 */
static int i2c_write_dma(i2c_master_ctrl_t * const p_ctrl,
                         uint8_t * const           p_src,
                         uint32_t const            bytes,
                         uint32_t const            timeout_ms,
                         bool const                use_irq)
{
    i2c_instance_ctrl_t *p_instance_ctrl = (i2c_instance_ctrl_t *)p_ctrl;
    i2c_dma_irq_t irq_ctx;
    dmac_id_t dmac_id;
    dmac_transfer_t xfer;
    uintptr_t base;
    uint32_t slave;
    uint32_t val;
    int ret = -1;

    if ((p_instance_ctrl == NULL) || (p_src == NULL) || (bytes < 2U) || (timeout_ms == 0U) ||
        (p_instance_ctrl->open != I2C_OPEN) || (p_instance_ctrl->slave_mode == true))
    {
        return -1;
    }

    base  = R_I2C_PRV_GetRegbase(p_instance_ctrl->p_cfg->channel);
    slave = p_instance_ctrl->p_cfg->slave;

    if (i2c_dma_start(p_instance_ctrl, &dmac_id, false, use_irq, &irq_ctx) != 0)
    {
        printf("ERROR: I2C DMA write: cannot open DMAC\r\n");
        return -1;
    }

    p_instance_ctrl->p_buff = p_src;
    p_instance_ctrl->total  = bytes;

    I2C_DBG("[I2C-DBG] WriteDma: ch=%d slave=0x%02lX bytes=%lu mode=%s DMAC(inst=%d ch=%d), 1st byte by PIO, %lu by DMA\r\n",
            (int)p_instance_ctrl->p_cfg->channel, (unsigned long)slave, (unsigned long)bytes,
            use_irq ? "interrupt" : "polling", (int)dmac_id.instance, (int)dmac_id.channel,
            (unsigned long)(bytes - 1U));
    I2C_DBG_FRAME("I2C DMA write TX", p_src, bytes);

    mmio_write32(base, R_I2C_ICMSR, 0);
    /* MDEE must be set, as in the interrupt driven path: the transmit DMA request is
     * raised from the MDE event. The I2C interrupt itself is not routed to the GIC here. */
    mmio_write32(base, R_I2C_ICMIER, R_I2C_MDE_BIT | R_I2C_MAT_BIT);
    mmio_write32(base, R_I2C_ICMAR, ((slave << 1) & ICMAR_MASK_WRITE));
    mmio_write32(base, R_I2C_ICTXD, p_src[0]);                   /* 1st byte by PIO */

    do {
        val = mmio_read32(base, R_I2C_ICMCR);
    } while ((val & R_I2C_FSDA_BIT) != 0U);

    /* Arm the DMAC for the remaining bytes. */
    R_UTILS_FlushDCache((uint32_t)(uintptr_t)(p_src + 1), bytes - 1U);
    xfer.src      = (uintptr_t)(p_src + 1);
    xfer.dst      = base + R_I2C_ICTXD;
    xfer.count    = bytes - 1U;
    xfer.unit     = DMAC_UNIT_1BYTE;
    xfer.src_mode = DMAC_ADDR_INCREMENT;
    xfer.dst_mode = DMAC_ADDR_FIXED;
    if (R_DMAC_Transfer(dmac_id, &xfer) != DMAC_SUCCESS)
    {
        goto fail;
    }

    I2C_DBG_REGS("I2C DMA write DMAC armed, before START", base);

    /* START + slave address */
    mmio_write32(base, R_I2C_ICMCR, 0x89);
    if (loc_WaitMsrEvent(p_instance_ctrl->p_cfg->channel, R_I2C_MAT_BIT) < 0)
    {
        printf("ERROR: I2C DMA write: address NACK\r\n");
        goto fail;
    }

    /* Clear ESG, enable the transmit DMA request, resume the transfer. */
    mmio_write32(base, R_I2C_ICMCR, 0x88);
    mmio_write32(base, R_I2C_ICDMAER, R_I2C_TMDMAE);
    val = mmio_read32(base, R_I2C_ICMSR) & ICMSR_MASK;
    val &= ~(R_I2C_MAT_BIT | R_I2C_MDE_BIT);
    mmio_write32(base, R_I2C_ICMSR, val);

    I2C_DBG_REGS("I2C DMA write address sent, TMDMAE on", base);
    I2C_DBG_DMAC(dmac_id, "I2C DMA write after TMDMAE on");

    if (i2c_dma_wait(dmac_id, use_irq ? &irq_ctx : NULL, timeout_ms) != 0)
    {
        printf("ERROR: I2C DMA write: DMA timeout\r\n");
        goto fail;
    }
    mmio_write32(base, R_I2C_ICDMAER, 0);

    /* Last byte has been moved to the shift register: send STOP. */
    if (loc_WaitMsrEvent(p_instance_ctrl->p_cfg->channel, R_I2C_MDE_BIT) < 0)
    {
        goto fail;
    }
    mmio_write32(base, R_I2C_ICMCR, 0x8A);
    val = mmio_read32(base, R_I2C_ICMSR) & ICMSR_MASK;
    val &= ~R_I2C_MDE_BIT;
    mmio_write32(base, R_I2C_ICMSR, val);

    if (loc_WaitMsrEvent(p_instance_ctrl->p_cfg->channel, R_I2C_MST_BIT) < 0)
    {
        goto fail;
    }
    val = mmio_read32(base, R_I2C_ICMSR) & ICMSR_MASK;
    val &= ~(uint32_t)R_I2C_MST_BIT;
    mmio_write32(base, R_I2C_ICMSR, val);
    I2C_DBG_REGS("I2C DMA write done (STOP sent)", base);
    ret = 0;
    goto done;

fail:
    I2C_DBG_REGS("I2C DMA write FAILED", base);
    I2C_DBG_DMAC(dmac_id, "I2C DMA write FAILED");
    mmio_write32(base, R_I2C_ICDMAER, 0);
    (void)i2c_abort_seq_master(p_instance_ctrl);
done:
    mmio_write32(base, R_I2C_ICMIER, 0);
    i2c_dma_stop(dmac_id, &irq_ctx);
    return ret;
}

/*
 * Master read using DMA. The first (bytes - 2) bytes are read from ICRXD by the
 * DMAC, the last two bytes are read by PIO so that the STOP condition can be
 * generated in time. Needs bytes >= 3. The buffer should be cache line aligned.
 */
static int i2c_read_dma(i2c_master_ctrl_t * const p_ctrl,
                        uint8_t * const           p_dest,
                        uint32_t const            bytes,
                        uint32_t const            timeout_ms,
                        bool const                use_irq)
{
    i2c_instance_ctrl_t *p_instance_ctrl = (i2c_instance_ctrl_t *)p_ctrl;
    r_i2c_Unit_t Unit;
    i2c_dma_irq_t irq_ctx;
    dmac_id_t dmac_id;
    dmac_transfer_t xfer;
    uintptr_t base;
    uint32_t slave;
    uint32_t val;
    int ret = -1;

    if ((p_instance_ctrl == NULL) || (p_dest == NULL) || (bytes < 3U) || (timeout_ms == 0U) ||
        (p_instance_ctrl->open != I2C_OPEN) || (p_instance_ctrl->slave_mode == true))
    {
        return -1;
    }

    Unit  = p_instance_ctrl->p_cfg->channel;
    base  = R_I2C_PRV_GetRegbase(Unit);
    slave = p_instance_ctrl->p_cfg->slave;

    if (i2c_dma_start(p_instance_ctrl, &dmac_id, true, use_irq, &irq_ctx) != 0)
    {
        printf("ERROR: I2C DMA read: cannot open DMAC\r\n");
        return -1;
    }

    p_instance_ctrl->p_buff = p_dest;
    p_instance_ctrl->total  = bytes;

    I2C_DBG("[I2C-DBG] ReadDma: ch=%d slave=0x%02lX bytes=%lu mode=%s DMAC(inst=%d ch=%d), %lu by DMA, last 2 by PIO\r\n",
            (int)Unit, (unsigned long)slave, (unsigned long)bytes,
            use_irq ? "interrupt" : "polling", (int)dmac_id.instance, (int)dmac_id.channel,
            (unsigned long)(bytes - 2U));

    mmio_write32(base, R_I2C_ICMSR, 0);
    /* MDRE must be set, as in the interrupt driven path: the receive DMA request is
     * raised from the MDR event. The I2C interrupt itself is not routed to the GIC here. */
    mmio_write32(base, R_I2C_ICMIER, R_I2C_MDR_BIT | R_I2C_MAT_BIT);
    mmio_write32(base, R_I2C_ICMAR, ((slave << 1) + 1U) & ICMAR_MASK_READ);

    do {
        val = mmio_read32(base, R_I2C_ICMCR);
    } while ((val & R_I2C_FSDA_BIT) != 0U);

    /* Arm the DMAC for the first (bytes - 2) bytes. */
    R_UTILS_InvalidateDCache((uint32_t)(uintptr_t)p_dest, bytes);
    xfer.src      = base + R_I2C_ICRXD;
    xfer.dst      = (uintptr_t)p_dest;
    xfer.count    = bytes - 2U;
    xfer.unit     = DMAC_UNIT_1BYTE;
    xfer.src_mode = DMAC_ADDR_FIXED;
    xfer.dst_mode = DMAC_ADDR_INCREMENT;
    if (R_DMAC_Transfer(dmac_id, &xfer) != DMAC_SUCCESS)
    {
        goto fail;
    }

    I2C_DBG_REGS("I2C DMA read DMAC armed, before START", base);

    /* START + slave address (read) */
    mmio_write32(base, R_I2C_ICMCR, 0x89);
    if (loc_WaitMsrEvent(Unit, R_I2C_MAT_BIT) < 0)
    {
        printf("ERROR: I2C DMA read: address NACK\r\n");
        goto fail;
    }

    /* Clear ESG, enable the receive DMA request, resume the transfer. */
    mmio_write32(base, R_I2C_ICMCR, 0x88);
    mmio_write32(base, R_I2C_ICDMAER, R_I2C_RMDMAE);
    val = mmio_read32(base, R_I2C_ICMSR) & ICMSR_MASK;
    val &= ~(R_I2C_MAT_BIT | R_I2C_MDR_BIT);
    mmio_write32(base, R_I2C_ICMSR, val);

    I2C_DBG_REGS("I2C DMA read address sent, RMDMAE on", base);
    I2C_DBG_DMAC(dmac_id, "I2C DMA read after RMDMAE on");

    if (i2c_dma_wait(dmac_id, use_irq ? &irq_ctx : NULL, timeout_ms) != 0)
    {
        printf("ERROR: I2C DMA read: DMA timeout\r\n");
        goto fail;
    }
    mmio_write32(base, R_I2C_ICDMAER, 0);
    R_UTILS_InvalidateDCache((uint32_t)(uintptr_t)p_dest, bytes);

    /* Next-to-last byte: generate STOP, then read it. */
    if (loc_WaitMsrEvent(Unit, R_I2C_MDR_BIT) < 0)
    {
        goto fail;
    }
    mmio_write32(base, R_I2C_ICMCR, 0x8A);
    p_dest[bytes - 2U] = (uint8_t)mmio_read32(base, R_I2C_ICRXD);
    val = mmio_read32(base, R_I2C_ICMSR) & ICMSR_MASK;
    val &= ~(uint32_t)R_I2C_MDR_BIT;
    mmio_write32(base, R_I2C_ICMSR, val);

    /* Last byte. */
    if (loc_WaitMsrEvent(Unit, R_I2C_MDR_BIT) < 0)
    {
        goto fail;
    }
    p_dest[bytes - 1U] = (uint8_t)mmio_read32(base, R_I2C_ICRXD);
    val = mmio_read32(base, R_I2C_ICMSR) & ICMSR_MASK;
    val &= ~(uint32_t)R_I2C_MDR_BIT;
    mmio_write32(base, R_I2C_ICMSR, val);

    /* Wait for the STOP condition. */
    if (loc_WaitMsrEvent(Unit, R_I2C_MST_BIT) < 0)
    {
        goto fail;
    }
    val = mmio_read32(base, R_I2C_ICMSR) & ICMSR_MASK;
    val &= ~(uint32_t)R_I2C_MST_BIT;
    mmio_write32(base, R_I2C_ICMSR, val);
    I2C_DBG_REGS("I2C DMA read done (STOP sent)", base);
    I2C_DBG_FRAME("I2C DMA read RX", p_dest, bytes);
    ret = 0;
    goto done;

fail:
    I2C_DBG_REGS("I2C DMA read FAILED", base);
    I2C_DBG_DMAC(dmac_id, "I2C DMA read FAILED");
    I2C_DBG_FRAME("I2C DMA read RX (partial)", p_dest, bytes);
    mmio_write32(base, R_I2C_ICDMAER, 0);
    (void)i2c_abort_seq_master(p_instance_ctrl);
done:
    mmio_write32(base, R_I2C_ICMIER, 0);
    i2c_dma_stop(dmac_id, &irq_ctx);
    return ret;
}
