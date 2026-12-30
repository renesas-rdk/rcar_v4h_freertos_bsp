/*
 * Copyright (c) 2026 Renesas Electronics Corporation and/or its affiliates
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */


#include "spi/r_msiof.h"

static msiof_ctrl_t g_msiof_ctrl[MSIOF_MAX_CHANNELS];

static const uintptr_t s_msiof_base[MSIOF_MAX_CHANNELS] = MSIOF_BASE_ADDR_TABLE_INIT;
static const unsigned int s_msiof_intid[MSIOF_MAX_CHANNELS] = MSIOF_INTID_TABLE_INIT;

#define MSIOF_BASE_ADDR(ch)     (s_msiof_base[(ch)])
#define INTID_MSIOF_CH(ch)      (s_msiof_intid[(ch)])

static spi_status_t msiof_modify_ctr_wait(uintptr_t base, uint32_t clr, uint32_t set);
static inline void msiof_clear_status(uintptr_t base);
static spi_status_t msiof_irq_setup(spi_channel_t channel);
static void msiof_irq_teardown(spi_channel_t channel);
static spi_status_t msiof_reset_regs(uintptr_t base);
static spi_status_t msiof_set_clk_regs(uintptr_t base, uint32_t spi_hz);
static bool msiof_calculate_frequency(uint32_t spi_hz, uint8_t *p_brps, uint8_t *p_brdv);
static spi_status_t msiof_set_pin_regs(uintptr_t base, spi_mode_t mode, spi_bit_order_t bit_order,
                                       uint32_t cs, spi_cs_polarity_t chip_select_polarity);
static spi_status_t msiof_stop(uintptr_t base, bool has_rx);
static spi_status_t msiof_dma_transfer(spi_channel_t channel, const void *tx_buf, void *rx_buf,
                                       size_t length, uint32_t timeout_ms);

const spi_hw_api_t g_spi_msiof_api =
{
    .open       = R_MSIOF_Open,
    .close      = R_MSIOF_Close,
    .write      = R_MSIOF_Write,
    .read       = R_MSIOF_Read,
    .write_read = R_MSIOF_WriteRead,
    .abort      = R_MSIOF_Abort,
    .is_busy    = R_MSIOF_IsBusy
};

spi_status_t R_MSIOF_Open(spi_channel_t channel, const spi_config_t *cfg)
{
    spi_status_t result;

    /* Validate parameters */
    if (((unsigned int)channel >= MSIOF_MAX_CHANNELS) || (cfg == NULL))
    {
        return SPI_E_INVALID_PARAM;
    }

    msiof_ctrl_t *ctrl = &g_msiof_ctrl[channel];

    /* 1. Check if the channel is already open */
    if (ctrl->is_open)
    {
        return SPI_E_ALREADY_OPEN;
    }

    /* 2. Reset MSIOF registers */
    result = msiof_reset_regs(MSIOF_BASE_ADDR(channel));
    if ( result != SPI_SUCCESS)
    {
        return result;
    }

    /* 3. Program baud rate clock dividers */
    result = msiof_set_clk_regs(MSIOF_BASE_ADDR(channel), cfg->frequency_hz);
    if (result != SPI_SUCCESS)
    {
        return result;
    }

    /* 4. Configure Pins, Mode, and Chip Select */
    result = msiof_set_pin_regs(MSIOF_BASE_ADDR(channel),
                                cfg->mode,
                                cfg->bit_order,
                                cfg->chip_select,
                                cfg->chip_select_polarity);
    if (result != SPI_SUCCESS)
    {
        return result;
    }

    /* 5. Set default FIFO watermarks (1 stage for PIO) */
    mmio_write32(MSIOF_BASE_ADDR(channel), MSIOF_SIFCTR, 0U);

    /* 6. Clear status and disable interrupts by default */
    msiof_clear_status(MSIOF_BASE_ADDR(channel));
    mmio_write32(MSIOF_BASE_ADDR(channel), MSIOF_SIIER, 0U);

    /* 7. Hook up the GIC interrupt if interrupt mode was requested */
    result = msiof_irq_setup(channel);
    if (result != SPI_SUCCESS)
    {
        return result;
    }

    ctrl->cfg = *cfg;
    ctrl->is_open = true;

    return SPI_SUCCESS;
}

spi_status_t R_MSIOF_Close(spi_channel_t channel)
{
    uintptr_t base;
    msiof_ctrl_t *ctrl;
    spi_status_t result;

    /* 1. Validate channel */
    if ((unsigned int)channel >= MSIOF_MAX_CHANNELS)
    {
        return SPI_E_INVALID_PARAM;
    }

    base = MSIOF_BASE_ADDR(channel);
    ctrl = &g_msiof_ctrl[channel];

    /* 2. Check whether this channel is actually open */
    if (!ctrl->is_open)
    {
        return SPI_E_NOT_OPEN;
    }

    /* 3. Stop any active MSIOF transfer */
    msiof_stop(base, true);

    /* 4. Disable all MSIOF interrupt sources */
    mmio_write32(base, MSIOF_SIIER, 0U);

    /* 6. Clear pending/error status */
    msiof_clear_status(base);

    /* 7. Reset MSIOF registers to a known state */
    result = msiof_reset_regs(base);
    if (result != SPI_SUCCESS)
    {
        return result;
    }

    msiof_irq_teardown(channel);

    /* 8. Clear software state */
    ctrl->is_open = false;
    ctrl->is_busy = false;

    return SPI_SUCCESS;
}

/***********************************************************************************************************************
 * Controller Reset & Register Configuration
 **********************************************************************************************************************/

static spi_status_t msiof_modify_ctr_wait(uintptr_t base, uint32_t clr, uint32_t set)
{
    uint32_t mask = clr | set;
    uint32_t data;
    uint32_t timeout = 5000U;

    data = mmio_read32(base, MSIOF_SICTR);
    data &= ~clr;
    data |= set;
    mmio_write32(base, MSIOF_SICTR, data);

    while (timeout > 0U)
    {
        data = mmio_read32(base, MSIOF_SICTR);
        if ((data & mask) == set)
        {
            return SPI_SUCCESS;
        }
        timeout--;
    }
    return SPI_E_TIMEOUT;
}

static inline void msiof_clear_status(uintptr_t base)
{
    uint32_t str = mmio_read32(base, MSIOF_SISTR);
    mmio_write32(base, MSIOF_SISTR, str);
}

/**
 * @brief MSIOF interrupt service routine.
 *
 * Runs in ISR context (called from vApplicationIRQHandler). It acknowledges the
 * hardware, remembers which flags fired and wakes the waiting task once the
 * transfer is complete or an error was reported.
 */
static void msiof_isr(void *data)
{
    msiof_ctrl_t *ctrl = (msiof_ctrl_t *)((Context_t *)data)->ctx;
    spi_channel_t channel = (spi_channel_t)((Context_t *)data)->channel_info;
    uintptr_t base = MSIOF_BASE_ADDR(channel);
    BaseType_t woken = pdFALSE;
    uint32_t ier = mmio_read32(base, MSIOF_SIIER);
    uint32_t str = mmio_read32(base, MSIOF_SISTR) & ier;
    uint32_t done_mask;

    if (str == 0U)
    {
        return; /* Not ours */
    }

    /* Acknowledge handled flags (W1C) */
    mmio_write32(base, MSIOF_SISTR, str);

    /* Store interrupt status */
    ctrl->irq_status |= str;

    /* Determine if the transfer is complete */
    done_mask = MSIOF_SISTR_TEOF | (ctrl->rx_active ? MSIOF_SISTR_REOF : 0U);

    /* Notify the waiting task if the transfer is complete or an error occurred */
    if (((ctrl->irq_status & (MSIOF_SISTR_TFOVF | MSIOF_SISTR_TFUDF)) != 0U) ||
        ((ctrl->irq_status & done_mask) == done_mask))
    {
        mmio_write32(base, MSIOF_SIIER, 0U);
        (void)xSemaphoreGiveFromISR(ctrl->completion, &woken);
        /* Yield the scheduler if a higher priority task is ready */
        portYIELD_FROM_ISR(woken);
    }
}

static spi_status_t msiof_irq_setup(spi_channel_t channel)
{
    unsigned int irq_id = INTID_MSIOF_CH(channel);
    msiof_ctrl_t *ctrl = &g_msiof_ctrl[channel];

    ctrl->completion = xSemaphoreCreateBinary();
    if (ctrl->completion == NULL)
    {
        return SPI_E_HW_FAILURE;
    }

    ctrl->irq_ctx.ctx          = ctrl;
    ctrl->irq_ctx.channel_info = channel;

    Irq_SetupEntry(irq_id, msiof_isr, &ctrl->irq_ctx);
    Irq_SetPriority(irq_id, IPRIORITY(3));
    Irq_Enable(irq_id);
    return SPI_SUCCESS;
}

static void msiof_irq_teardown(spi_channel_t channel)
{
    msiof_ctrl_t *ctrl = &g_msiof_ctrl[channel];
    if (ctrl->completion != NULL)
    {
        Irq_RemoveEntry(INTID_MSIOF_CH(channel));
        vSemaphoreDelete(ctrl->completion);
        ctrl->completion = NULL;
    }
}

static spi_status_t msiof_reset_regs(uintptr_t base)
{
    uint32_t mask = MSIOF_SICTR_TXRST | MSIOF_SICTR_RXRST;
    uint32_t timeout = 5000U;
    uint32_t data;

    data = mmio_read32(base, MSIOF_SICTR);
    data |= mask;
    mmio_write32(base, MSIOF_SICTR, data);

    while (timeout > 0U)
    {
        data = mmio_read32(base, MSIOF_SICTR);
        if ((data & mask) == 0U)
        {
            return SPI_SUCCESS;
        }
        timeout--;
    }
    return SPI_E_TIMEOUT;
}

/**
 * @brief Calculate and program baud rate registers MSOCKCR, SITSCR & SIRSCR.
 *
 * SPI clock = PLL5VCO / (2 * 2 * (1 + DIV) * (1 + BRPS) * 2^(1 + BRDV))
 *           = 800 MHZ / ((1 + DIV) * (1 + BRPS) * 2^(1 + BRDV))
 * 
 */
static spi_status_t msiof_set_clk_regs(uintptr_t base, uint32_t spi_hz)
{
    uint8_t brps, brdv;

    if (spi_hz == 0U)
    {
        return SPI_E_INVALID_PARAM;
    }

    /* Initialize MSIOF clock to 80 MHz */
    mmio_write32_masked(MSIOF_MSOCKCR, 0U, MSIOF_MSOCKCR_DIV, MSIOF_MSOCKCR_DIV_MASK);

    if (!msiof_calculate_frequency(spi_hz, &brps, &brdv))
    {
        return SPI_E_INVALID_PARAM;
    }

    mmio_write16(base, MSIOF_SITSCR, (uint16_t)(MSIOF_SITSCR_BRDV(brdv) | 
                                                MSIOF_SITSCR_BRPS(brps)));
    mmio_write16(base, MSIOF_SIRSCR, (uint16_t)(MSIOF_SIRSCR_BRDV(brdv) | 
                                                MSIOF_SIRSCR_BRPS(brps)));
    return SPI_SUCCESS;
}

static bool msiof_calculate_frequency(uint32_t spi_hz,
                             uint8_t *p_brps,
                             uint8_t *p_brdv)
{
    uint32_t best_hz = 0U;
    uint8_t best_brps = 0U;
    uint8_t best_brdv = 0U;
    uint32_t div = MSIOF_MSOCKCR_DIV;

    if ((spi_hz == 0U) ||
        (div > MSIOF_DIV_MAX) ||
        (p_brps == NULL) ||
        (p_brdv == NULL))
    {
        return false;
    }

   for (uint32_t brdv_setting = 0U;
        brdv_setting <= MSIOF_BRDV_MAX;
         brdv_setting++)
    {
        uint64_t brdv_divider = 1ULL << (brdv_setting + 1U);

        for (uint32_t brps_setting = 0U;
             brps_setting <= MSIOF_BRPS_MAX;
             brps_setting++)
        {
            uint64_t total_divider =
                ((uint64_t)div + 1ULL) *
                ((uint64_t)brps_setting + 1ULL) *
                brdv_divider;

            uint32_t actual_hz =
                (uint32_t)((uint64_t)MSIOF_PARENT_CLK_HZ /
                           total_divider);

            /*
             * Do not select a frequency above the requested
             * SPI frequency.
             */
            if (actual_hz > spi_hz)
            {
                continue;
            }

            /*
             * Select the highest achievable frequency that does
             * not exceed the requested frequency.
             */
            if (actual_hz > best_hz)
            {
                best_hz = actual_hz;
                best_brps = (uint8_t)brps_setting;
                best_brdv = (uint8_t)brdv_setting;
            }
        }
    }

    if (best_hz == 0U)
    {
        return false;
    }
    *p_brps = best_brps;
    *p_brdv = best_brdv;

    return true;
}

/**
 * @brief Configure Mode, Pin polarity, Phase, and Chip Select.
 *
 */
static spi_status_t msiof_set_pin_regs(uintptr_t base,
                                       spi_mode_t mode,
                                       spi_bit_order_t bit_order,
                                       uint32_t cs,
                                       spi_cs_polarity_t chip_select_polarity)
{
    bool cpol = (mode == SPI_MODE_2 || mode == SPI_MODE_3);
    bool cpha = (mode == SPI_MODE_1 || mode == SPI_MODE_3);
    bool edge = cpol ^ (!cpha);
    uint32_t tmp = 0U;

    /* SPI config mode for MSIOF */
    tmp = MSIOF_SITMDR1_SYNCMD_SPI | MSIOF_SITMDR1_FLD_1 | MSIOF_SITMDR1_XXSTP |
          MSIOF_SITMDR1_TRMD | MSIOF_SITMDR1_PCON;

    if (chip_select_polarity == SPI_CS_ACTIVE_LOW)
    {
        tmp |= MSIOF_SITMDR1_SYNCAC;
    }
    if (bit_order == SPI_BIT_ORDER_LSB_FIRST)
    {
        tmp |= MSIOF_SITMDR1_BITLSB;
    }
    tmp |= ((uint32_t)cs << 26) & MSIOF_SITMDR1_SYNCCH_MASK;

    mmio_write32(base, MSIOF_SITMDR1, tmp);

    /* R-Car Gen4 MUST_TX: lower 16 bits of SIRMDR1 are zeroed, and TRMD/PCON are TX-only */
    mmio_write32(base, MSIOF_SIRMDR1, (tmp & ~0x0000FFFFUL) & ~(MSIOF_SITMDR1_TRMD | MSIOF_SITMDR1_PCON));

    /* Configure transmit/receive clock/edge polarity */
    tmp = MSIOF_SICTR_TSCKIZ_SCK | MSIOF_SICTR_RSCKIZ_SCK;
    if (cpol)
    {
        tmp |= MSIOF_SICTR_TSCKIZ_POL | MSIOF_SICTR_RSCKIZ_POL;
    }
    if (edge)
    {
        tmp |= MSIOF_SICTR_TEDG | MSIOF_SICTR_REDG;
    }
    tmp |= MSIOF_SICTR_TXDIZ_LOW;

    mmio_write32(base, MSIOF_SICTR, tmp);
    return SPI_SUCCESS;
}

static void msiof_set_mode_regs(uintptr_t base,
                                const void *tx_buf,
                                void *rx_buf,
                                uint32_t bits,
                                uint32_t words)
{
    uint32_t dr2 = MSIOF_SITMDR2_BITLEN(bits) | MSIOF_SITMDR2_WDLEN(words);

    if (tx_buf != NULL)
    {
        mmio_write32(base, MSIOF_SITMDR2, dr2);
    }
    else
    {
        /* Dummy TX: clock still generated for RX */
        mmio_write32(base, MSIOF_SITMDR2, dr2);
    }

    if (rx_buf != NULL)
    {
        mmio_write32(base, MSIOF_SIRMDR2, dr2);
    }
}

static spi_status_t msiof_start(uintptr_t base, bool has_rx)
{
    spi_status_t result;

    /*
     * Per the R-Car Gen4 MSIOF hardware manual (SICTR.TSCKE description):
     * "When transmitting data, set this bit to 1 before setting the TFSE
     * and TXE bits." TSCKE must be enabled first.
     */
    result = msiof_modify_ctr_wait(base, 0, MSIOF_SICTR_TSCKE);
    if (result != SPI_SUCCESS)
    {
#if SPI_CFG_LOG_ENABLE
        printf("[MSIOF] start: TSCKE wait timed out, SICTR=0x%08lX\r\n",
               (unsigned long)mmio_read32(base, MSIOF_SICTR));
#endif
        return result;
    }

    if (has_rx)
    {
        result = msiof_modify_ctr_wait(base, 0, MSIOF_SICTR_RXE);
        if (result != SPI_SUCCESS)
        {
#if SPI_CFG_LOG_ENABLE
            printf("[MSIOF] start: RXE wait timed out, SICTR=0x%08lX\r\n",
                   (unsigned long)mmio_read32(base, MSIOF_SICTR));
#endif
            return result;
        }
    }

    result = msiof_modify_ctr_wait(base, 0, MSIOF_SICTR_TXE);
    if (result != SPI_SUCCESS)
    {
#if SPI_CFG_LOG_ENABLE
        printf("[MSIOF] start: TXE wait timed out, SICTR=0x%08lX\r\n",
               (unsigned long)mmio_read32(base, MSIOF_SICTR));
#endif
        return result;
    }

    /* Start transfer by asserting frame sync */
    result = msiof_modify_ctr_wait(base, 0, MSIOF_SICTR_TFSE);
#if SPI_CFG_LOG_ENABLE
    if (result != SPI_SUCCESS)
    {
        printf("[MSIOF] start: TFSE wait timed out, SICTR=0x%08lX\r\n",
               (unsigned long)mmio_read32(base, MSIOF_SICTR));
    }
#endif
    return result;
}

static spi_status_t msiof_stop(uintptr_t base, bool has_rx)
{
    spi_status_t result;

    result = msiof_modify_ctr_wait(base, MSIOF_SICTR_TFSE, 0);
    result |= msiof_modify_ctr_wait(base, MSIOF_SICTR_TXE, 0);
    if (has_rx)
    {
        result |= msiof_modify_ctr_wait(base, MSIOF_SICTR_RXE, 0);
    }
    result |= msiof_modify_ctr_wait(base, MSIOF_SICTR_TSCKE, 0);

    return result;
}

/***********************************************************************************************************************
 * FIFO Write and Read Routines (MSB alignment: data shifted by 32 - bits)
 **********************************************************************************************************************/
static void msiof_write_fifo(uintptr_t base, const void *tx_buf, uint32_t words, uint32_t bits)
{
    uint32_t fs = 32U - bits;
    uint32_t i;

    if (tx_buf == NULL)
    {
        /* Transmit dummy zero frames */
        for (i = 0; i < words; i++)
        {
            mmio_write32(base, MSIOF_SITFDR, 0U);
        }
        return;
    }

    if (bits <= 8U)
    {
        const uint8_t *b = (const uint8_t *)tx_buf;
        for (i = 0; i < words; i++)
        {
            mmio_write32(base, MSIOF_SITFDR, (uint32_t)b[i] << fs);
        }
    }
    else if (bits <= 16U)
    {
        const uint16_t *b = (const uint16_t *)tx_buf;
        for (i = 0; i < words; i++)
        {
            mmio_write32(base, MSIOF_SITFDR, (uint32_t)b[i] << fs);
        }
    }
    else
    {
        const uint32_t *b = (const uint32_t *)tx_buf;
        for (i = 0; i < words; i++)
        {
            mmio_write32(base, MSIOF_SITFDR, b[i] << fs);
        }
    }
}

static void msiof_read_fifo(uintptr_t base, void *rx_buf, uint32_t words, uint32_t bits)
{
    uint32_t fs = 32U - bits;
    uint32_t i;

    if (rx_buf == NULL)
    {
        /* Discard incoming FIFO data */
        for (i = 0; i < words; i++)
        {
            (void)mmio_read32(base, MSIOF_SIRFDR);
        }
        return;
    }

    if (bits <= 8U)
    {
        uint8_t *b = (uint8_t *)rx_buf;
        for (i = 0; i < words; i++)
        {
            uint32_t raw = mmio_read32(base, MSIOF_SIRFDR);
            b[i] = (uint8_t)(raw >> fs);
#if SPI_CFG_LOG_ENABLE
            printf("[MSIOF] SIRFDR[%lu] raw=0x%08lX -> byte=0x%02X\r\n",
                   (unsigned long)i, (unsigned long)raw, b[i]);
#endif
        }
    }
    else if (bits <= 16U)
    {
        uint16_t *b = (uint16_t *)rx_buf;
        for (i = 0; i < words; i++)
        {
            b[i] = (uint16_t)(mmio_read32(base, MSIOF_SIRFDR) >> fs);
        }
    }
    else
    {
        uint32_t *b = (uint32_t *)rx_buf;
        for (i = 0; i < words; i++)
        {
            b[i] = mmio_read32(base, MSIOF_SIRFDR) >> fs;
        }
    }
}

/**
 * @brief Transfer a single chunk (up to FIFO depth words).
 */
static spi_status_t msiof_transfer_chunk(spi_channel_t channel,
                                    const void *tx_buf,
                                    void *rx_buf,
                                    uint32_t words,
                                    uint32_t timeout_ms)
{
    uintptr_t base = MSIOF_BASE_ADDR(channel);
    msiof_ctrl_t *ctrl = &g_msiof_ctrl[channel];
    uint32_t bits  = ctrl->cfg.bits_per_word;
    bool has_rx    = (rx_buf != NULL);
    uint32_t str = 0U;
    spi_status_t result;

    /* Clear any pending status flags before setting up transfer */
    msiof_clear_status(base);

    /* Setup frame size */
    msiof_set_mode_regs(base, tx_buf, rx_buf, bits, words);

    /* Pre-fill TX FIFO */
    msiof_write_fifo(base, tx_buf, words, bits);

    /* Clear status flags once more right before starting */
    msiof_clear_status(base);

    /* Drop any stale wake-up, then arm the interrupt sources */
    (void)xSemaphoreTake(ctrl->completion, 0U);
    ctrl->irq_status = 0U;
    ctrl->rx_active = has_rx;
    /* Enable TX end-of-frame, overflow, and underflow interrupts;
    * enable RX end-of-frame interrupt when RX is used.
    */
    mmio_write32(base, MSIOF_SIIER, MSIOF_SIIER_TEOFE | MSIOF_SIIER_TFOVFE | MSIOF_SIIER_TFUDFE |
                (has_rx ? MSIOF_SIIER_REOFE : 0U));

    /* Start transmission */
    result = msiof_start(base, has_rx);
    if (result != SPI_SUCCESS)
    {
        mmio_write32(base, MSIOF_SIIER, 0U);
        msiof_stop(base, has_rx);
        return SPI_E_HW_FAILURE;
    }

#if SPI_CFG_LOG_ENABLE
    printf("[MSIOF] chunk start: words=%lu bits=%lu has_rx=%d SISTR=0x%08lX\r\n",
           (unsigned long)words, (unsigned long)bits, (int)has_rx,
           (unsigned long)mmio_read32(base, MSIOF_SISTR));
#endif

    /* Sleep until the ISR reports end-of-frame or an error */
    if (xSemaphoreTake(ctrl->completion, pdMS_TO_TICKS(timeout_ms)) != pdTRUE)
    {
        mmio_write32(base, MSIOF_SIIER, 0U);
        msiof_stop(base, has_rx);
        msiof_clear_status(base);
#if SPI_CFG_LOG_ENABLE
        printf("[MSIOF] chunk timeout (irq): SISTR=0x%08lX\r\n",
                (unsigned long)mmio_read32(base, MSIOF_SISTR));
#endif
        return SPI_E_TIMEOUT; /* Timeout */
    }

    str = ctrl->irq_status;
    if (str & MSIOF_SISTR_TFOVF)
    {
        msiof_stop(base, has_rx);
        msiof_clear_status(base);
        return SPI_E_HW_FAILURE;
    }
    if (str & MSIOF_SISTR_TFUDF)
    {
        msiof_stop(base, has_rx);
        msiof_clear_status(base);
        return SPI_E_HW_FAILURE;
    }

#if SPI_CFG_LOG_ENABLE
    printf("[MSIOF] chunk done: SISTR=0x%08lX\r\n", (unsigned long)str);
#endif

    /* Read RX FIFO in case Read and write */
    if (has_rx)
    {
        msiof_read_fifo(base, rx_buf, words, bits);

#if SPI_CFG_LOG_ENABLE
        printf("[MSIOF] chunk RX bytes: ");
        if (bits <= 8U)
        {
            const uint8_t *b = (const uint8_t *)rx_buf;
            for (uint32_t i = 0; i < words; i++)
            {
                printf("%02X ", b[i]);
            }
        }
        else if (bits <= 16U)
        {
            const uint16_t *b = (const uint16_t *)rx_buf;
            for (uint32_t i = 0; i < words; i++)
            {
                printf("%04X ", b[i]);
            }
        }
        else
        {
            const uint32_t *b = (const uint32_t *)rx_buf;
            for (uint32_t i = 0; i < words; i++)
            {
                printf("%08lX ", (unsigned long)b[i]);
            }
        }
        printf("\r\n");
#endif
    }

    /* Clear status register (W1C) */
    msiof_clear_status(base);

    /* Stop hardware clocks */
    msiof_stop(base, has_rx);

    return SPI_SUCCESS;
}

spi_status_t R_MSIOF_WriteRead(spi_channel_t channel,
                               const void *tx_buf,
                               void *rx_buf,
                               size_t length,
                               uint32_t timeout_ms)
{
    if ((unsigned int)channel >= MSIOF_MAX_CHANNELS || length == 0U)
    {
        return SPI_E_INVALID_PARAM;
    }

    uint32_t bytes_per_word;
    size_t total_words;
    size_t words_left;
    size_t words_transferred = 0;
    const uint8_t *p_tx = (const uint8_t *)tx_buf;
    uint8_t *p_rx = (uint8_t *)rx_buf;

    msiof_ctrl_t *ctrl = &g_msiof_ctrl[channel];
    if (ctrl->is_open == false)
    {
        return SPI_E_NOT_OPEN;
    }

    /* DMA mode: Write / Read / WriteRead all go through the DMAC. */
    if (ctrl->cfg.dma_enable)
    {
        return msiof_dma_transfer(channel, tx_buf, rx_buf, length, timeout_ms);
    }

    if (ctrl->is_busy)
    {
        return SPI_E_BUSY;
    }
    ctrl->is_busy = true;

    bytes_per_word = (ctrl->cfg.bits_per_word + 7U) / 8U;
    total_words = length / bytes_per_word;
    words_left = total_words;

    while (words_left > 0U)
    {
        uint32_t chunk_words = (uint32_t)((words_left > MSIOF_FIFO_DEPTH) ? MSIOF_FIFO_DEPTH : words_left);
        spi_status_t result = msiof_transfer_chunk(channel, p_tx, p_rx, chunk_words, timeout_ms);

        if (result != SPI_SUCCESS)
        {
            ctrl->is_busy = false;
            return result;
        }

        if (p_tx != NULL)
        {
            /* Move to next frame position*/
            p_tx += (chunk_words * bytes_per_word);
        }

        if (p_rx != NULL)
        {
            /* Move to next frame position*/
            p_rx += (chunk_words * bytes_per_word);
        }

        words_left -= chunk_words;
        words_transferred += chunk_words;
    }
    ctrl->is_busy = false;
    return SPI_SUCCESS;
}

spi_status_t R_MSIOF_Write(spi_channel_t channel,
                      const void *p_tx_data,
                      size_t length,
                      uint32_t timeout_ms)
{
    return R_MSIOF_WriteRead(channel, p_tx_data, NULL, length, timeout_ms);
}

spi_status_t R_MSIOF_Read(spi_channel_t channel,
                     void *p_rx_data,
                     size_t length,
                     uint32_t timeout_ms)
{
    return R_MSIOF_WriteRead(channel, NULL, p_rx_data, length, timeout_ms);
}

spi_status_t R_MSIOF_Abort(spi_channel_t channel)
{
    uintptr_t base;
    msiof_ctrl_t *ctrl;

    if ((unsigned int)channel >= MSIOF_MAX_CHANNELS)
    {
        return SPI_E_INVALID_PARAM;
    }

    ctrl = &g_msiof_ctrl[channel];
    if (!ctrl->is_open)
    {
        return SPI_E_NOT_OPEN;
    }

    base = MSIOF_BASE_ADDR(channel);
    mmio_write32(base, MSIOF_SIIER, 0U);
    (void)msiof_stop(base, true);
    msiof_clear_status(base);

    /* Wake up a task that may still be waiting for this transfer */
    if (ctrl->completion != NULL)
    {
        (void)xSemaphoreGive(ctrl->completion);
    }

    return SPI_SUCCESS;
}

bool R_MSIOF_IsBusy(spi_channel_t channel)
{
    if ((unsigned int)channel >= MSIOF_MAX_CHANNELS)
    {
        return false;
    }

    return g_msiof_ctrl[channel].is_busy;
}

/***********************************************************************************************************************
 * DMA transfer (SYS-DMAC)
 **********************************************************************************************************************/

#if MSIOF_DMA_DEBUG
#define MSIOF_DMA_LOG(...)    printf("[MSIOF-DMA] " __VA_ARGS__)

static void msiof_dma_dump_regs(const char *tag, uintptr_t base)
{
    printf("[MSIOF-DMA] %s: SICTR=0x%08lX SISTR=0x%08lX SIIER=0x%08lX SIFCTR=0x%08lX SITMDR2=0x%08lX SIRMDR2=0x%08lX\r\n",
           tag,
           (unsigned long)mmio_read32(base, MSIOF_SICTR), (unsigned long)mmio_read32(base, MSIOF_SISTR),
           (unsigned long)mmio_read32(base, MSIOF_SIIER), (unsigned long)mmio_read32(base, MSIOF_SIFCTR),
           (unsigned long)mmio_read32(base, MSIOF_SITMDR2), (unsigned long)mmio_read32(base, MSIOF_SIRMDR2));
}
#else
#define MSIOF_DMA_LOG(...)                 ((void)0)
#define msiof_dma_dump_regs(tag, base)     ((void)0)
#endif

static const dmac_request_t s_msiof_dma_rx_request[MSIOF_MAX_CHANNELS] = MSIOF_DMA_RX_REQUEST_TABLE_INIT;
static const dmac_request_t s_msiof_dma_tx_request[MSIOF_MAX_CHANNELS] = MSIOF_DMA_TX_REQUEST_TABLE_INIT;

/* The FIFO holds one 32-bit entry per word (data MSB aligned): stage buffers. */
static uint32_t s_dma_tx_words[MSIOF_FIFO_DEPTH] __attribute__((aligned(64)));
static uint32_t s_dma_rx_words[MSIOF_FIFO_DEPTH] __attribute__((aligned(64)));

static void msiof_dma_pack_tx(const void *tx_buf, uint32_t words, uint32_t bits)
{
    uint32_t fs = 32U - bits;
    uint32_t i;

    for (i = 0U; i < words; i++)
    {
        uint32_t v = 0U;

        if (tx_buf != NULL)
        {
            if (bits <= 8U)
            {
                v = (uint32_t)((const uint8_t *)tx_buf)[i];
            }
            else if (bits <= 16U)
            {
                v = (uint32_t)((const uint16_t *)tx_buf)[i];
            }
            else
            {
                v = ((const uint32_t *)tx_buf)[i];
            }
        }
        s_dma_tx_words[i] = v << fs;
    }
}

static void msiof_dma_unpack_rx(void *rx_buf, uint32_t words, uint32_t bits)
{
    uint32_t fs = 32U - bits;
    uint32_t i;

    for (i = 0U; i < words; i++)
    {
        uint32_t v = s_dma_rx_words[i] >> fs;

        if (bits <= 8U)
        {
            ((uint8_t *)rx_buf)[i] = (uint8_t)v;
        }
        else if (bits <= 16U)
        {
            ((uint16_t *)rx_buf)[i] = (uint16_t)v;
        }
        else
        {
            ((uint32_t *)rx_buf)[i] = v;
        }
    }
}

/* DMAC interrupt callback (DMA interrupt mode). Called once per DMA channel. */
static void msiof_dma_callback(dmac_event_t event, void *p_context)
{
    msiof_ctrl_t *ctrl = (msiof_ctrl_t *)p_context;
    BaseType_t woken = pdFALSE;

    if (event != DMAC_EVENT_TRANSFER_END)
    {
        ctrl->dma_error = true;
    }

    if ((__atomic_sub_fetch(&ctrl->dma_pending, 1U, __ATOMIC_SEQ_CST) == 0U) || ctrl->dma_error)
    {
        (void)xSemaphoreGiveFromISR(ctrl->completion, &woken);
        portYIELD_FROM_ISR(woken);
    }
}

/* Transfer one chunk (<= MSIOF_FIFO_DEPTH words) with DMA. */
static spi_status_t msiof_dma_chunk(spi_channel_t channel,
                                    dmac_id_t tx_id,
                                    dmac_id_t rx_id,
                                    const void *tx_buf,
                                    void *rx_buf,
                                    uint32_t words,
                                    uint32_t timeout_ms)
{
    uintptr_t base = MSIOF_BASE_ADDR(channel);
    uint32_t bits = g_msiof_ctrl[channel].cfg.bits_per_word;
    bool has_rx = (rx_buf != NULL);
    TickType_t start;
    TickType_t timeout_ticks = pdMS_TO_TICKS(timeout_ms);
    uint32_t done_mask = MSIOF_SISTR_TEOF | (has_rx ? MSIOF_SISTR_REOF : 0U);
    spi_status_t result = SPI_E_TIMEOUT;
    uint32_t fctr;
    dmac_transfer_t xfer;
    int32_t rc;
    msiof_ctrl_t *ctrl = &g_msiof_ctrl[channel];
    bool use_irq = ctrl->cfg.dma_irq;

    msiof_dma_pack_tx(tx_buf, words, bits);
    R_UTILS_FlushDCache((uint32_t)(uintptr_t)s_dma_tx_words, words * sizeof(uint32_t));
    if (has_rx)
    {
        R_UTILS_InvalidateDCache((uint32_t)(uintptr_t)s_dma_rx_words, words * sizeof(uint32_t));
    }

    msiof_clear_status(base);
    msiof_set_mode_regs(base, s_dma_tx_words, rx_buf, bits, words);

    /* DMA request when at least one FIFO entry is free (TX) / filled (RX). */
    fctr = mmio_read32(base, MSIOF_SIFCTR);
    fctr &= ~(MSIOF_SIFCTR_TFWM_MASK | MSIOF_SIFCTR_RFWM_MASK);
    fctr |= MSIOF_SIFCTR_TFWM_1 | MSIOF_SIFCTR_RFWM_1;
    mmio_write32(base, MSIOF_SIFCTR, fctr);

    if (use_irq)
    {
        /* Drop a stale wake-up, then tell the callbacks how many channels to wait for. */
        (void)xSemaphoreTake(ctrl->completion, 0U);
        ctrl->dma_error   = false;
        ctrl->dma_pending = has_rx ? 2U : 1U;
    }

    /* Arm the receive channel first, then the transmit channel. */
    if (has_rx)
    {
        xfer.src      = base + MSIOF_SIRFDR;
        xfer.dst      = (uintptr_t)s_dma_rx_words;
        xfer.count    = words;
        xfer.unit     = DMAC_UNIT_4BYTE;
        xfer.src_mode = DMAC_ADDR_FIXED;
        xfer.dst_mode = DMAC_ADDR_INCREMENT;
        rc = R_DMAC_Transfer(rx_id, &xfer);
        if (rc != DMAC_SUCCESS)
        {
            MSIOF_DMA_LOG("RX R_DMAC_Transfer failed rc=%d\r\n", (int)rc);
            return SPI_E_HW_FAILURE;
        }
    }

    xfer.src      = (uintptr_t)s_dma_tx_words;
    xfer.dst      = base + MSIOF_SITFDR;
    xfer.count    = words;
    xfer.unit     = DMAC_UNIT_4BYTE;
    xfer.src_mode = DMAC_ADDR_INCREMENT;
    xfer.dst_mode = DMAC_ADDR_FIXED;
    rc = R_DMAC_Transfer(tx_id, &xfer);
    if (rc != DMAC_SUCCESS)
    {
        MSIOF_DMA_LOG("TX R_DMAC_Transfer failed rc=%d\r\n", (int)rc);
        result = SPI_E_HW_FAILURE;
        goto cleanup;
    }

    mmio_write32(base, MSIOF_SIIER,
                 MSIOF_SIIER_TDMAE | MSIOF_SIIER_TDREQE |
                 (has_rx ? (MSIOF_SIIER_RDMAE | MSIOF_SIIER_RDREQE) : 0U));

    msiof_dma_dump_regs("before start", base);
    if (msiof_start(base, has_rx) != SPI_SUCCESS)
    {
        MSIOF_DMA_LOG("msiof_start failed\r\n");
        result = SPI_E_HW_FAILURE;
        goto cleanup;
    }

    start = xTaskGetTickCount();
    if (use_irq)
    {
        /* Sleep until the DMAC interrupt(s) report the end of the DMA transfer. */
        if (xSemaphoreTake(ctrl->completion, timeout_ticks) != pdTRUE)
        {
            MSIOF_DMA_LOG("timeout waiting for DMAC interrupt (pending=%lu)\r\n", (unsigned long)ctrl->dma_pending);
            goto cleanup;
        }
        if (ctrl->dma_error)
        {
            MSIOF_DMA_LOG("DMAC reported an error\r\n");
            result = SPI_E_HW_FAILURE;
            goto cleanup;
        }
    }

    /* Poll for end of frame (and, in polling mode, completion of the DMA channels). */
    while ((xTaskGetTickCount() - start) <= timeout_ticks)
    {
        uint32_t status = mmio_read32(base, MSIOF_SISTR);

        if ((status & MSIOF_DMA_ERROR_MASK) != 0U)
        {
            MSIOF_DMA_LOG("error flags in SISTR=0x%08lX\r\n", (unsigned long)status);
            result = SPI_E_HW_FAILURE;
            break;
        }
        if (((status & done_mask) == done_mask) &&
            (use_irq || (R_DMAC_IsComplete(tx_id) &&
                         (!has_rx || R_DMAC_IsComplete(rx_id)))))
        {
            result = SPI_SUCCESS;
            break;
        }
    }

cleanup:
    if (result != SPI_SUCCESS)
    {
        MSIOF_DMA_LOG("chunk failed result=%d words=%lu bits=%lu has_rx=%d\r\n",
                      (int)result, (unsigned long)words, (unsigned long)bits, (int)has_rx);
        msiof_dma_dump_regs("at failure", base);
    }
    mmio_write32(base, MSIOF_SIIER, 0U);
    (void)msiof_stop(base, has_rx);
    msiof_clear_status(base);

    if (result == SPI_SUCCESS)
    {
        if (has_rx)
        {
            R_UTILS_InvalidateDCache((uint32_t)(uintptr_t)s_dma_rx_words, words * sizeof(uint32_t));
            msiof_dma_unpack_rx(rx_buf, words, bits);
        }
    }

    return result;
}

static spi_status_t msiof_dma_transfer(spi_channel_t channel,
                                       const void *tx_buf,
                                       void *rx_buf,
                                       size_t length,
                                       uint32_t timeout_ms)
{
    msiof_ctrl_t *ctrl;
    dmac_id_t tx_id;
    dmac_id_t rx_id;
    dmac_cfg_t dma_cfg;
    bool rx_opened = false;
    int32_t open_rc;
    spi_status_t result = SPI_SUCCESS;
    uint32_t bytes_per_word;
    size_t words_left;
    const uint8_t *p_tx = (const uint8_t *)tx_buf;
    uint8_t *p_rx = (uint8_t *)rx_buf;

    if (((unsigned int)channel >= MSIOF_MAX_CHANNELS) || (length == 0U) || (timeout_ms == 0U))
    {
        return SPI_E_INVALID_PARAM;
    }

    ctrl = &g_msiof_ctrl[channel];
    if (!ctrl->is_open)
    {
        return SPI_E_NOT_OPEN;
    }
    if (ctrl->is_busy)
    {
        return SPI_E_BUSY;
    }

    /* DMAC instance and channels come from the open-time configuration. */
    tx_id.instance = ctrl->cfg.dma_instance;
    tx_id.channel  = ctrl->cfg.dma_tx_channel;
    rx_id.instance = ctrl->cfg.dma_instance;
    rx_id.channel  = ctrl->cfg.dma_rx_channel;
    if (((unsigned int)tx_id.instance >= (unsigned int)DMAC_INSTANCE_MAX) ||
        ((unsigned int)tx_id.channel >= (unsigned int)DMAC_CHANNEL_MAX) ||
        ((unsigned int)rx_id.channel >= (unsigned int)DMAC_CHANNEL_MAX) ||
        (tx_id.channel == rx_id.channel))
    {
        return SPI_E_INVALID_PARAM;
    }

    /* Buffers hold 8, 16 or 32 bit items, same as the PIO functions. */
    bytes_per_word = (ctrl->cfg.bits_per_word + 7U) / 8U;
    if ((length % bytes_per_word) != 0U)
    {
        return SPI_E_INVALID_PARAM;
    }
    words_left = length / bytes_per_word;

    ctrl->is_busy = true;

    /* Transmit channel (always used: it also generates the clock). */
    memset(&dma_cfg, 0, sizeof(dma_cfg));
    dma_cfg.request    = s_msiof_dma_tx_request[channel];
    dma_cfg.p_callback = ctrl->cfg.dma_irq ? msiof_dma_callback : NULL;   /* NULL = polling */
    dma_cfg.p_context  = ctrl;
    open_rc = R_DMAC_Open(tx_id, &dma_cfg);
    if (open_rc != DMAC_SUCCESS)
    {
        MSIOF_DMA_LOG("TX R_DMAC_Open failed rc=%d (inst=%d ch=%d request=%d)\r\n", (int)open_rc,
                      (int)tx_id.instance, (int)tx_id.channel, (int)dma_cfg.request);
        ctrl->is_busy = false;
        return SPI_E_HW_FAILURE;
    }

    if (rx_buf != NULL)
    {
        dma_cfg.request = s_msiof_dma_rx_request[channel];
        open_rc = R_DMAC_Open(rx_id, &dma_cfg);
        if (open_rc != DMAC_SUCCESS)
        {
            MSIOF_DMA_LOG("RX R_DMAC_Open failed rc=%d (inst=%d ch=%d request=%d)\r\n", (int)open_rc,
                          (int)rx_id.instance, (int)rx_id.channel, (int)dma_cfg.request);
            result = SPI_E_HW_FAILURE;
        }
        else
        {
            rx_opened = true;
        }
    }

    while ((result == SPI_SUCCESS) && (words_left > 0U))
    {
        uint32_t chunk = (uint32_t)((words_left > MSIOF_FIFO_DEPTH) ? MSIOF_FIFO_DEPTH : words_left);

        result = msiof_dma_chunk(channel, tx_id, rx_id, p_tx, p_rx, chunk, timeout_ms);

        if (p_tx != NULL)
        {
            p_tx += chunk * bytes_per_word;
        }
        if (p_rx != NULL)
        {
            p_rx += chunk * bytes_per_word;
        }
        words_left -= chunk;
    }

    /* Close also stops a channel that is still running after an error. */
    if (rx_opened)
    {
        (void)R_DMAC_Close(rx_id);
    }
    (void)R_DMAC_Close(tx_id);

    ctrl->is_busy = false;
    return result;
}
