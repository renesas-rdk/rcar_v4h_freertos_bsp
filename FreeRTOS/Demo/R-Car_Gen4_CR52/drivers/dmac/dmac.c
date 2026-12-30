/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "interrupts.h"
#include "r_mmio_common.h"
#include "module_controller.h"
#include "dmac/dmac.h"

/*
 * RT-DMAC (RDM*) and SYS-DMAC (SDM*) have identical register offsets and bit
 * layouts, so the RDM* macros of device_cfg.h are used for both controllers.
 */

#if DMAC_DEBUG
#define DMAC_LOG(...)    printf("[DMAC] " __VA_ARGS__)
#else
#define DMAC_LOG(...)    ((void)0)
#endif

#define DMAC_MODULE_TIMEOUT_MS     100U
#define DMAC_WAIT_GUARD            1024U
#define DMAC_TCR_MAX               0xFFFFFFU
#define DMAC_IRQ_PRIORITY          3U

/* State of one DMA channel, kept inside the driver. */
typedef struct
{
    dmac_id_t  id;
    dmac_cfg_t cfg;
    Context_t  irq_context;
    bool       is_open;
} dmac_channel_ctrl_t;

/* Module stop / reset control of each controller. */
static const mstpcr_t g_dmac_module[DMAC_INSTANCE_MAX] =
{
    [DMAC_RT0]  = MSTPCR_MODULE_RTDMAC0,
    [DMAC_RT1]  = MSTPCR_MODULE_RTDMAC1,
    [DMAC_RT2]  = MSTPCR_MODULE_RTDMAC2,
    [DMAC_RT3]  = MSTPCR_MODULE_RTDMAC3,
    [DMAC_SYS0] = MSTPCR_MODULE_SYSDMAC1,
    [DMAC_SYS1] = MSTPCR_MODULE_SYSDMAC2,
};

/* TS[3:2] / TS[1:0] encoding for each dmac_unit_t. */
static const uint32_t g_unit_chcr[] =
{
    [DMAC_UNIT_1BYTE]  = DMAC_RDMCHCR_TS_3_2_0 | DMAC_RDMCHCR_TS_1_0_0,
    [DMAC_UNIT_2BYTE]  = DMAC_RDMCHCR_TS_3_2_0 | DMAC_RDMCHCR_TS_1_0_1,
    [DMAC_UNIT_4BYTE]  = DMAC_RDMCHCR_TS_3_2_0 | DMAC_RDMCHCR_TS_1_0_2,
    [DMAC_UNIT_8BYTE]  = DMAC_RDMCHCR_TS_3_2_1 | DMAC_RDMCHCR_TS_1_0_3,
    [DMAC_UNIT_16BYTE] = DMAC_RDMCHCR_TS_3_2_0 | DMAC_RDMCHCR_TS_1_0_3,
    [DMAC_UNIT_32BYTE] = DMAC_RDMCHCR_TS_3_2_1 | DMAC_RDMCHCR_TS_1_0_0,
    [DMAC_UNIT_64BYTE] = DMAC_RDMCHCR_TS_3_2_1 | DMAC_RDMCHCR_TS_1_0_1,
};

static const uint32_t g_src_mode_chcr[] =
{
    [DMAC_ADDR_FIXED]     = DMAC_RDMCHCR_SM_1_0_FIXED,
    [DMAC_ADDR_INCREMENT] = DMAC_RDMCHCR_SM_1_0_INC,
    [DMAC_ADDR_DECREMENT] = DMAC_RDMCHCR_SM_1_0_DEC,
};

static const uint32_t g_dst_mode_chcr[] =
{
    [DMAC_ADDR_FIXED]     = DMAC_RDMCHCR_DM_1_0_FIXED,
    [DMAC_ADDR_INCREMENT] = DMAC_RDMCHCR_DM_1_0_INC,
    [DMAC_ADDR_DECREMENT] = DMAC_RDMCHCR_DM_1_0_DEC,
};

/* Per instance: controller initialised. Per channel: driver state. */
static bool                g_instance_ready[DMAC_INSTANCE_MAX];
static dmac_channel_ctrl_t g_channel[DMAC_INSTANCE_MAX][DMAC_CHANNEL_MAX];

static inline bool dmac_id_valid(dmac_id_t id)
{
    return ((uint32_t)id.instance < (uint32_t)DMAC_INSTANCE_MAX) &&
           ((uint32_t)id.channel < (uint32_t)DMAC_CHANNEL_MAX);
}

static inline bool dmac_is_rt_instance(dmac_instance_t instance)
{
    return instance <= DMAC_RT3;
}

static inline uintptr_t dmac_ch_base(dmac_id_t id)
{
    return g_dmac_base[id.instance] + ((uintptr_t)id.channel * DMAC_CH_STRIDE);
}

static inline uint32_t dmac_irq_id(dmac_id_t id)
{
    return g_dmac_intid[id.instance][id.channel];
}

static inline void dmac_barrier(void)
{
    __asm__ volatile("dsb sy" ::: "memory");
}

static bool dmac_wait_disabled(uintptr_t ch_base)
{
    uint32_t guard = DMAC_WAIT_GUARD;

    while (guard-- != 0U)
    {
        if ((mmio_read32(ch_base, DMAC_RDMCHCR) & DMAC_RDMCHCR_DE) == 0U)
        {
            return true;
        }
    }
    return false;
}

static bool dmac_params_valid(dmac_id_t id, const dmac_cfg_t *p_cfg)
{
    if (!dmac_id_valid(id) || ((uint32_t)p_cfg->request >= (uint32_t)DMAC_REQUEST_MAX))
    {
        return false;
    }

    /* The request must belong to the controller type (RT / SYS) of the instance. */
    return (g_dmac_request_info[p_cfg->request].controller == DMAC_CONTROLLER_RT) ==
           dmac_is_rt_instance(id.instance);
}

#if DMAC_DEBUG
static void dmac_dump_regs(const char *tag, dmac_id_t id, dmac_request_t request)
{
    uintptr_t ch = dmac_ch_base(id);
    uintptr_t cp = g_dmac_cp_base[id.instance];

    printf("[DMAC] %s inst=%d ch=%d: DMOR=0x%04X CHCR=0x%08lX TCR=0x%08lX SAR=0x%08lX DAR=0x%08lX RS=0x%04X (request dmars=0x%02X)\r\n",
           tag, (int)id.instance, (int)id.channel,
           (unsigned)mmio_read16(cp, DMAC_RDMOR),
           (unsigned long)mmio_read32(ch, DMAC_RDMCHCR), (unsigned long)mmio_read32(ch, DMAC_RDMTCR),
           (unsigned long)mmio_read32(ch, DMAC_RDMSAR), (unsigned long)mmio_read32(ch, DMAC_RDMDAR),
           (unsigned)mmio_read16(ch, DMAC_RDMRS), (unsigned)g_dmac_request_info[request].dmars);
}
#else
#define dmac_dump_regs(tag, id, request)    ((void)0)
#endif

/* Enable clock + initialise DMAOR of a controller (once per instance). */
static int32_t dmac_instance_init(dmac_instance_t instance)
{
    const mstpcr_t module = g_dmac_module[instance];
    const uintptr_t base_public = g_dmac_cp_base[instance];
    uint16_t dmor;

    if (g_instance_ready[instance])
    {
        return DMAC_SUCCESS;
    }

    {
        module_control_result_t rc_clk = module_clock_enable(module, DMAC_MODULE_TIMEOUT_MS);
        module_control_result_t rc_rst = (rc_clk == MODULE_CONTROL_OK) ?
                                         module_reset_release(module, DMAC_MODULE_TIMEOUT_MS) : rc_clk;

        if ((rc_clk != MODULE_CONTROL_OK) || (rc_rst != MODULE_CONTROL_OK))
        {
            DMAC_LOG("instance %d: module clock rc=%d, reset release rc=%d\r\n",
                     (int)instance, (int)rc_clk, (int)rc_rst);
            return DMAC_E_HW_FAILURE;
        }
    }

    dmor = mmio_read16(base_public, DMAC_RDMOR);
    if ((dmor & (DMAC_RDMOR_DME | DMAC_RDMOR_AE)) != DMAC_RDMOR_DME)
    {
        /* Disable, then enable DMA transfer on all channels. */
        mmio_write16(base_public, DMAC_RDMOR, 0U);
        mmio_write16(base_public, DMAC_RDMOR, (uint16_t)(DMAC_RDMOR_PR_1_0_FIXED | DMAC_RDMOR_DME));

        dmor = mmio_read16(base_public, DMAC_RDMOR);
        if ((dmor & (DMAC_RDMOR_DME | DMAC_RDMOR_AE)) != DMAC_RDMOR_DME)
        {
            DMAC_LOG("instance %d: DMOR=0x%04X after enable (expected DME=1, AE=0)\r\n",
                     (int)instance, (unsigned)dmor);
            return DMAC_E_HW_FAILURE;
        }
    }

    g_instance_ready[instance] = true;
    return DMAC_SUCCESS;
}

static void dmac_irq_handler(void *p_arg)
{
    Context_t *p_irq_ctx = (Context_t *)p_arg;
    dmac_channel_ctrl_t *p_ch = (dmac_channel_ctrl_t *)p_irq_ctx->ctx;
    uintptr_t ch_base = dmac_ch_base(p_ch->id);
    uint32_t chcr = mmio_read32(ch_base, DMAC_RDMCHCR);
    bool notify = false;
    dmac_event_t event = DMAC_EVENT_TRANSFER_END;

    if ((chcr & DMAC_RDMCHCR_CAE) != 0U)
    {
        /* Address error: clear the flag and stop the channel. */
        chcr &= ~(DMAC_RDMCHCR_CAE | DMAC_RDMCHCR_DE);
        mmio_write32(ch_base, DMAC_RDMCHCR, chcr);
        event  = DMAC_EVENT_ERROR;
        notify = true;
    }
    else if ((chcr & DMAC_RDMCHCR_TE) != 0U)
    {
        /* Transfer end: clear TE and disable the channel. */
        chcr &= ~(DMAC_RDMCHCR_TE | DMAC_RDMCHCR_DE);
        mmio_write32(ch_base, DMAC_RDMCHCR, chcr);
        notify = true;
    }
    else
    {
        /* Spurious / not ours: nothing to do. */
    }

    if (notify && (p_ch->cfg.p_callback != NULL))
    {
        p_ch->cfg.p_callback(event, p_ch->cfg.p_context);
    }
}

int32_t R_DMAC_Open(dmac_id_t id, const dmac_cfg_t *p_cfg)
{
    int32_t ret;
    dmac_channel_ctrl_t *p_ch;

    if ((p_cfg == NULL) || !dmac_params_valid(id, p_cfg))
    {
        DMAC_LOG("Open: invalid parameter (cfg=%p)\r\n", (const void *)p_cfg);
        DMAC_LOG("Open: inst=%d ch=%d request=%d (request/instance type mismatch or out of range)\r\n",
                 (int)id.instance, (int)id.channel, (p_cfg != NULL) ? (int)p_cfg->request : -1);
        return DMAC_E_INVALID_PARAM;
    }

    p_ch = &g_channel[id.instance][id.channel];

    taskENTER_CRITICAL();
    if (p_ch->is_open)
    {
        taskEXIT_CRITICAL();
        DMAC_LOG("Open: inst=%d ch=%d already in use\r\n", (int)id.instance, (int)id.channel);
        return DMAC_E_ALREADY_OPEN;
    }
    p_ch->is_open = true;     /* reserve the channel */
    taskEXIT_CRITICAL();

    ret = dmac_instance_init(id.instance);
    if (ret != DMAC_SUCCESS)
    {
        p_ch->is_open = false;
        return ret;
    }

    p_ch->id  = id;
    p_ch->cfg = *p_cfg;

    /* Reset the channel registers. */
    mmio_write32(dmac_ch_base(id), DMAC_RDMCHCLR, DMAC_RDMCHCLR_CLR_CLEAR);
    DMAC_LOG("Open: inst=%d ch=%d request=%d dmars=0x%02X callback=%s\r\n",
             (int)id.instance, (int)id.channel, (int)p_cfg->request,
             (unsigned)g_dmac_request_info[p_cfg->request].dmars,
             (p_cfg->p_callback != NULL) ? "irq" : "poll");

    if (p_cfg->p_callback != NULL)
    {
        uint32_t irq_id = dmac_irq_id(id);

        p_ch->irq_context.ctx          = p_ch;
        p_ch->irq_context.channel_info = 0;
        Irq_SetupEntry(irq_id, (IrqHandlerFn)dmac_irq_handler, &p_ch->irq_context);
        Irq_SetPriority(irq_id, IPRIORITY(DMAC_IRQ_PRIORITY));
        Irq_Enable(irq_id);
    }

    return DMAC_SUCCESS;
}

static int32_t dmac_transfer_common(dmac_id_t id, const dmac_transfer_t *p_transfer, bool auto_req)
{
    dmac_channel_ctrl_t *p_ch;
    uintptr_t ch_base;
    uint32_t chcr;
    uint32_t src_hi;
    uint32_t dst_hi;
    uint32_t align;

    if ((p_transfer == NULL) || !dmac_id_valid(id))
    {
        return DMAC_E_INVALID_PARAM;
    }
    p_ch = &g_channel[id.instance][id.channel];
    if (!p_ch->is_open)
    {
        return DMAC_E_NOT_OPEN;
    }

    if (((uint32_t)p_transfer->unit > (uint32_t)DMAC_UNIT_64BYTE) ||
        ((uint32_t)p_transfer->src_mode > (uint32_t)DMAC_ADDR_DECREMENT) ||
        ((uint32_t)p_transfer->dst_mode > (uint32_t)DMAC_ADDR_DECREMENT) ||
        (p_transfer->count == 0U) || (p_transfer->count > DMAC_TCR_MAX))
    {
        DMAC_LOG("Transfer: invalid unit/mode/count (unit=%d count=%lu)\r\n",
                 (int)p_transfer->unit, (unsigned long)p_transfer->count);
        return DMAC_E_INVALID_PARAM;
    }
    align = 1U << (uint32_t)p_transfer->unit;
    if (((p_transfer->src % align) != 0U) || ((p_transfer->dst % align) != 0U))
    {
        DMAC_LOG("Transfer: address not aligned to %lu: src=0x%08lX dst=0x%08lX\r\n",
                 (unsigned long)align, (unsigned long)p_transfer->src, (unsigned long)p_transfer->dst);
        return DMAC_E_INVALID_PARAM;
    }
    /* Decrement is prohibited for units larger than 4 bytes. */
    if ((p_transfer->unit > DMAC_UNIT_4BYTE) &&
        ((p_transfer->src_mode == DMAC_ADDR_DECREMENT) || (p_transfer->dst_mode == DMAC_ADDR_DECREMENT)))
    {
        return DMAC_E_INVALID_PARAM;
    }

    ch_base = dmac_ch_base(id);

    /* DMA master must be enabled without address error. */
    {
        uint16_t dmor = mmio_read16(g_dmac_cp_base[id.instance], DMAC_RDMOR);
        if ((dmor & (DMAC_RDMOR_DME | DMAC_RDMOR_AE)) != DMAC_RDMOR_DME)
        {
            DMAC_LOG("Transfer: DMOR=0x%04X (DME must be 1 and AE 0)\r\n", (unsigned)dmor);
            return DMAC_E_HW_FAILURE;
        }
    }

    /* DE stays set after a finished transfer (TE = 1) when no interrupt clears it:
     * only a channel with DE = 1 and TE = 0 is really running. */
    chcr = mmio_read32(ch_base, DMAC_RDMCHCR);
    if (((chcr & DMAC_RDMCHCR_DE) != 0U) && ((chcr & DMAC_RDMCHCR_TE) == 0U))
    {
        dmac_dump_regs("Transfer: channel busy", id, p_ch->cfg.request);
        return DMAC_E_BUSY;
    }

    src_hi = (uint32_t)(((uint64_t)p_transfer->src) >> 32U);
    dst_hi = (uint32_t)(((uint64_t)p_transfer->dst) >> 32U);

    mmio_write32(ch_base, DMAC_RDMCHCLR, DMAC_RDMCHCLR_CLR_CLEAR);
    mmio_write32(ch_base, DMAC_RDMSAR, (uint32_t)p_transfer->src);
    mmio_write32(ch_base, DMAC_RDMDAR, (uint32_t)p_transfer->dst);
    mmio_write32(ch_base, DMAC_RDMFIXSAR, src_hi);
    mmio_write32(ch_base, DMAC_RDMFIXDAR, dst_hi);
    mmio_write32(ch_base, DMAC_RDMADR40MODE,
                 ((src_hi | dst_hi) != 0U) ? DMAC_RDMADR40MODE_ADR40_ADDR_40
                                           : DMAC_RDMADR40MODE_ADR40_LEGACY_32);
    mmio_write32(ch_base, DMAC_RDMTCR, p_transfer->count);
    if (!auto_req)
    {
        mmio_write16(ch_base, DMAC_RDMRS, g_dmac_request_info[p_ch->cfg.request].dmars);
    }
    dmac_barrier();     /* Configuration must be visible before DE starts DMA. */

    chcr = (auto_req ? DMAC_RDMCHCR_RS_3_0_AUTO_REQ : DMAC_RDMCHCR_RS_3_0_EXT_RS) |
           g_unit_chcr[p_transfer->unit] |
           g_src_mode_chcr[p_transfer->src_mode] |
           g_dst_mode_chcr[p_transfer->dst_mode];
    if (p_ch->cfg.p_callback != NULL)
    {
        chcr |= DMAC_RDMCHCR_IE_ENABLE;
    }

    mmio_write32(ch_base, DMAC_RDMCHCR, chcr | DMAC_RDMCHCR_DE_ENABLE);

    /* The channel must report DE (or already be done for very short transfers). */
    if (((mmio_read32(ch_base, DMAC_RDMCHCR) & (DMAC_RDMCHCR_DE | DMAC_RDMCHCR_TE)) == 0U))
    {
        dmac_dump_regs("Transfer: DE not set after start", id, p_ch->cfg.request);
        return DMAC_E_HW_FAILURE;
    }

    dmac_dump_regs("Transfer: started", id, p_ch->cfg.request);
    return DMAC_SUCCESS;
}

int32_t R_DMAC_Transfer(dmac_id_t id, const dmac_transfer_t *p_transfer)
{
    return dmac_transfer_common(id, p_transfer, false);
}

int32_t R_DMAC_TransferAuto(dmac_id_t id, const dmac_transfer_t *p_transfer)
{
    return dmac_transfer_common(id, p_transfer, true);
}

void R_DMAC_DebugDump(dmac_id_t id, const char *tag)
{
    uintptr_t ch;
    uintptr_t cp;
    uint32_t chcr;

    if (!dmac_id_valid(id))
    {
        printf("[DMAC] %s: invalid id\r\n", tag);
        return;
    }

    ch   = dmac_ch_base(id);
    cp   = g_dmac_cp_base[id.instance];
    chcr = mmio_read32(ch, DMAC_RDMCHCR);

    printf("[DMAC] %s inst=%d ch=%d open=%d: DMOR=0x%04X CHCR=0x%08lX (DE=%lu TE=%lu IE=%lu) TCR=0x%08lX SAR=0x%08lX DAR=0x%08lX RS=0x%04X CHCRB=0x%08lX DREQOS=0x%08lX\r\n",
           tag, (int)id.instance, (int)id.channel, g_channel[id.instance][id.channel].is_open ? 1 : 0,
           (unsigned)mmio_read16(cp, DMAC_RDMOR), (unsigned long)chcr,
           (unsigned long)(chcr & 1U), (unsigned long)((chcr >> 1) & 1U), (unsigned long)((chcr >> 2) & 1U),
           (unsigned long)mmio_read32(ch, DMAC_RDMTCR), (unsigned long)mmio_read32(ch, DMAC_RDMSAR),
           (unsigned long)mmio_read32(ch, DMAC_RDMDAR), (unsigned)mmio_read16(ch, DMAC_RDMRS),
           (unsigned long)mmio_read32(ch, DMAC_RDMCHCRB), (unsigned long)mmio_read32(ch, DMAC_RDMDREQOS));
}

bool R_DMAC_IsComplete(dmac_id_t id)
{
    uintptr_t ch_base;

    if (!dmac_id_valid(id) || !g_channel[id.instance][id.channel].is_open)
    {
        return false;
    }

    ch_base = dmac_ch_base(id);
    return ((mmio_read32(ch_base, DMAC_RDMCHCR) & DMAC_RDMCHCR_TE) != 0U) &&
           (mmio_read32(ch_base, DMAC_RDMTCR) == 0U);
}

int32_t R_DMAC_Close(dmac_id_t id)
{
    dmac_channel_ctrl_t *p_ch;
    uintptr_t ch_base;
    uint32_t chcr;
    int32_t ret = DMAC_SUCCESS;

    if (!dmac_id_valid(id))
    {
        return DMAC_E_INVALID_PARAM;
    }
    p_ch = &g_channel[id.instance][id.channel];
    if (!p_ch->is_open)
    {
        return DMAC_E_NOT_OPEN;
    }

    if (p_ch->cfg.p_callback != NULL)
    {
        Irq_Disable(dmac_irq_id(id));
        Irq_RemoveEntry(dmac_irq_id(id));
    }

    ch_base = dmac_ch_base(id);
    chcr = mmio_read32(ch_base, DMAC_RDMCHCR);
    mmio_write32(ch_base, DMAC_RDMCHCR, chcr & ~(DMAC_RDMCHCR_DE | DMAC_RDMCHCR_IE));
    if (!dmac_wait_disabled(ch_base))
    {
        ret = DMAC_E_TIMEOUT;
    }
    mmio_write32(ch_base, DMAC_RDMCHCLR, DMAC_RDMCHCLR_CLR_CLEAR);

    p_ch->is_open = false;
    return ret;
}
