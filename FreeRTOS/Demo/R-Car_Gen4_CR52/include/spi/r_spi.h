/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef R_SPI_H
#define R_SPI_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "device_cfg.h"

typedef enum
{
    SPI_SUCCESS =            0,
    SPI_E_INVALID_PARAM =   -1,
    SPI_E_ALREADY_OPEN =    -2,
    SPI_E_NOT_OPEN =        -3,
    SPI_E_BUSY =            -4,
    SPI_E_TIMEOUT =       -5,
    SPI_E_TRANSFER =      -6,
    SPI_E_HW_FAILURE =       -7
} spi_status_t;

typedef enum
{
    SPI_MODE_0 = 0,
    SPI_MODE_1 = 1,
    SPI_MODE_2 = 2,
    SPI_MODE_3 = 3
} spi_mode_t;

typedef enum
{
    SPI_BIT_ORDER_MSB_FIRST,
    SPI_BIT_ORDER_LSB_FIRST
} spi_bit_order_t;

typedef enum
{
    SPI_CS_ACTIVE_LOW,
    SPI_CS_ACTIVE_HIGH
} spi_cs_polarity_t;

typedef enum
{
    SPI_BITS_PER_WORD_8  = 8,
    SPI_BITS_PER_WORD_16 = 16,
    SPI_BITS_PER_WORD_32 = 32
} spi_bits_per_word_t;

typedef struct
{
    uint32_t frequency_hz;
    spi_mode_t mode;
    spi_bits_per_word_t bits_per_word;
    spi_bit_order_t bit_order;
    uint32_t chip_select;
    spi_cs_polarity_t chip_select_polarity;
    bool dma_enable;        /* true: Write / Read / WriteRead use the DMAC */
    bool dma_irq;           /* with dma_enable: true = wait for DMAC interrupt, false = poll */
    dmac_instance_t dma_instance;   /* with dma_enable: DMAC controller (DMAC_RT0..3, DMAC_SYS0/1) */
    dmac_channel_t  dma_tx_channel; /* with dma_enable: DMAC channel for TX */
    dmac_channel_t  dma_rx_channel; /* with dma_enable: DMAC channel for RX (needs to differ from TX) */
} spi_config_t;

typedef struct
{
    spi_status_t (*open)(spi_channel_t channel,
                      const spi_config_t *p_config);

    spi_status_t (*close)(spi_channel_t channel);

    spi_status_t (*write)(spi_channel_t channel,
                       const void *p_tx_data,
                       size_t length,
                       uint32_t timeout_ms);

    spi_status_t (*read)(spi_channel_t channel,
                      void *p_rx_data,
                      size_t length,
                      uint32_t timeout_ms);

    spi_status_t (*write_read)(spi_channel_t channel,
                            const void *p_tx_data,
                            void *p_rx_data,
                            size_t length,
                            uint32_t timeout_ms);

    spi_status_t (*abort)(spi_channel_t channel);

    bool (*is_busy)(spi_channel_t channel);
} spi_hw_api_t;

extern const spi_hw_api_t g_spi_msiof_api;

spi_status_t R_SPI_Open(spi_channel_t channel,
               const spi_config_t *cfg);

spi_status_t R_SPI_Close(spi_channel_t channel);

spi_status_t R_SPI_Write(spi_channel_t channel,
                const void *buf,
                size_t len,
                uint32_t timeout_ms);

spi_status_t R_SPI_Read(spi_channel_t channel,
               void *buf,
               size_t len,
               uint32_t timeout_ms);

spi_status_t R_SPI_WriteRead(spi_channel_t channel,
                    const void *tx,
                    void *rx,
                    size_t len,
                    uint32_t timeout_ms);

spi_status_t R_SPI_Abort(spi_channel_t channel);

bool R_SPI_IsBusy(spi_channel_t channel);


#ifdef __cplusplus
}
#endif

#endif
