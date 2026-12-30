/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#include "spi/r_spi.h"

static const spi_hw_api_t * const s_spi_hw_api[SPI_CHANNEL_MAX] = SPI_HW_API_TABLE_INIT;

static const spi_hw_api_t *spi_get_hw_api(spi_channel_t channel)
{
    if ((unsigned int)channel >= (unsigned int)SPI_CHANNEL_MAX)
    {
        return NULL;
    }

    return s_spi_hw_api[channel];
}

spi_status_t R_SPI_Open(spi_channel_t channel, const spi_config_t *cfg)
{
    const spi_hw_api_t *p_hw_api = spi_get_hw_api(channel);

    if ((p_hw_api == NULL) ||
        (p_hw_api->open == NULL) ||
        (cfg == NULL) ||
        (cfg->mode > SPI_MODE_3) ||
        ((cfg->bits_per_word != SPI_BITS_PER_WORD_8) &&
         (cfg->bits_per_word != SPI_BITS_PER_WORD_16) &&
         (cfg->bits_per_word != SPI_BITS_PER_WORD_32)) ||
        ((cfg->chip_select_polarity != SPI_CS_ACTIVE_LOW) &&
         (cfg->chip_select_polarity != SPI_CS_ACTIVE_HIGH)))
    {
        return SPI_E_INVALID_PARAM;
    }

    return p_hw_api->open(channel, cfg);
}

spi_status_t R_SPI_Close(spi_channel_t channel)
{
    const spi_hw_api_t *p_hw_api = spi_get_hw_api(channel);

    if ((p_hw_api == NULL) || (p_hw_api->close == NULL))
    {
        return SPI_E_INVALID_PARAM;
    }

    return p_hw_api->close(channel);
}

spi_status_t R_SPI_Write(spi_channel_t channel,
                         const void *buf,
                         size_t len,
                         uint32_t timeout_ms)
{
    const spi_hw_api_t *p_hw_api = spi_get_hw_api(channel);

    if ((p_hw_api == NULL) || (p_hw_api->write == NULL) ||
        (buf == NULL) || (len == 0U))
    {
        return SPI_E_INVALID_PARAM;
    }

    return p_hw_api->write(channel, buf, len, timeout_ms);
}

spi_status_t R_SPI_Read(spi_channel_t channel,
                        void *buf,
                        size_t len,
                        uint32_t timeout_ms)
{
    const spi_hw_api_t *p_hw_api = spi_get_hw_api(channel);

    if ((p_hw_api == NULL) || (p_hw_api->read == NULL) ||
        (buf == NULL) || (len == 0U))
    {
        return SPI_E_INVALID_PARAM;
    }

    return p_hw_api->read(channel, buf, len, timeout_ms);
}

spi_status_t R_SPI_WriteRead(spi_channel_t channel,
                             const void *tx,
                             void *rx,
                             size_t len,
                             uint32_t timeout_ms)
{
    const spi_hw_api_t *p_hw_api = spi_get_hw_api(channel);

    if ((p_hw_api == NULL) || (p_hw_api->write_read == NULL) ||
        (tx == NULL) || (rx == NULL) || (len == 0U))
    {
        return SPI_E_INVALID_PARAM;
    }

    return p_hw_api->write_read(channel, tx, rx, len, timeout_ms);
}

spi_status_t R_SPI_Abort(spi_channel_t channel)
{
    const spi_hw_api_t *p_hw_api = spi_get_hw_api(channel);

    if ((p_hw_api == NULL) || (p_hw_api->abort == NULL))
    {
        return SPI_E_INVALID_PARAM;
    }

    return p_hw_api->abort(channel);
}

bool R_SPI_IsBusy(spi_channel_t channel)
{
    const spi_hw_api_t *p_hw_api = spi_get_hw_api(channel);

    if ((p_hw_api == NULL) || (p_hw_api->is_busy == NULL))
    {
        return false;
    }

    return p_hw_api->is_busy(channel);
}
