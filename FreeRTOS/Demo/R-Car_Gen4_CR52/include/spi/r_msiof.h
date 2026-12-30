/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef R_MSIOF_H
#define R_MSIOF_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include "device_cfg.h"
#include "r_mmio_common.h"
#include "spi/r_spi.h"
#include "dmac/dmac.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "interrupts.h"
#include "module_controller.h"
#include "rcar_utils.h"


typedef struct
{
    spi_config_t        cfg;
    bool                is_open;
    bool                is_busy;
    Context_t           irq_ctx;        /* Interrupt context */
    SemaphoreHandle_t   completion;     /* Semaphore to signal transfer completion */
    volatile uint32_t   irq_status;     /* Interrupt status */
    volatile bool       rx_active;      /* Write and read */
    volatile uint32_t   dma_pending;    /* DMA channels still running (DMA interrupt mode) */
    volatile bool       dma_error;      /* A DMA channel reported an error (DMA interrupt mode) */
} msiof_ctrl_t;

extern const spi_hw_api_t g_spi_msiof_api;


spi_status_t R_MSIOF_Open(spi_channel_t channel,
                       const spi_config_t *p_config);

spi_status_t R_MSIOF_Close(spi_channel_t channel);

spi_status_t R_MSIOF_Write(spi_channel_t channel,
                        const void *p_tx_data,
                        size_t length,
                        uint32_t timeout_ms);

spi_status_t R_MSIOF_Read(spi_channel_t channel,
                       void *p_rx_data,
                       size_t length,
                       uint32_t timeout_ms);

spi_status_t R_MSIOF_WriteRead(spi_channel_t channel,
                            const void *p_tx_data,
                            void *p_rx_data,
                            size_t length,
                            uint32_t timeout_ms);

spi_status_t R_MSIOF_Abort(spi_channel_t channel);

bool R_MSIOF_IsBusy(spi_channel_t channel);


#ifdef __cplusplus
}
#endif

#endif
