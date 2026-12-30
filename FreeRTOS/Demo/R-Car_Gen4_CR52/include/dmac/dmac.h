/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#ifndef DMAC_H
#define DMAC_H

/**
 * @defgroup DMAC_Module DMAC driver (RT-DMAC / SYS-DMAC)
 * @brief    Generic DMA channel driver shared by MSIOF (SPI), I2C and CAN FD.
 *
 * The caller picks the controller instance (DMAC_RT0..3, DMAC_SYS0, DMAC_SYS1)
 * and the channel (0 - 15) with a dmac_id_t. The driver keeps the channel state
 * internally, so no control structure has to be allocated by the caller.
 *
 * Typical usage:
 * @code
 *   dmac_id_t  id  = { DMAC_SYS1, DMAC_CHANNEL_15 };
 *   dmac_cfg_t cfg = { .request = DMAC_REQUEST_MSIOF4_RX };
 *   R_DMAC_Open(id, &cfg);
 *   R_DMAC_Transfer(id, &xfer);
 *   ...wait for the callback / R_DMAC_IsComplete()...
 *   R_DMAC_Close(id);
 * @endcode
 * @{
 */

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "interrupts.h"
#include "device_cfg.h"   /* dmac_instance_t, dmac_channel_t, dmac_id_t, dmac_request_t */

/** Return codes of the API. */
typedef enum
{
    DMAC_SUCCESS          =  0,
    DMAC_E_INVALID_PARAM  = -1,
    DMAC_E_ALREADY_OPEN   = -2,
    DMAC_E_NOT_OPEN       = -3,
    DMAC_E_BUSY           = -4,
    DMAC_E_TIMEOUT        = -5,
    DMAC_E_TRANSFER       = -6,
    DMAC_E_HW_FAILURE     = -7
} dmac_status_t;

/** Source / destination address behaviour. */
typedef enum
{
    DMAC_ADDR_FIXED = 0,
    DMAC_ADDR_INCREMENT,
    DMAC_ADDR_DECREMENT
} dmac_addr_mode_t;

/** Size of one transfer unit (count counts in these units). */
typedef enum
{
    DMAC_UNIT_1BYTE = 0,
    DMAC_UNIT_2BYTE,
    DMAC_UNIT_4BYTE,
    DMAC_UNIT_8BYTE,
    DMAC_UNIT_16BYTE,
    DMAC_UNIT_32BYTE,
    DMAC_UNIT_64BYTE
} dmac_unit_t;

/** Event reported to the user callback. */
typedef enum
{
    DMAC_EVENT_TRANSFER_END = 0,   /**< TE: all data transferred.            */
    DMAC_EVENT_ERROR               /**< CAE: address error, channel stopped. */
} dmac_event_t;

typedef void (*dmac_callback_t)(dmac_event_t event, void *p_context);

/** Channel configuration, passed to R_DMAC_Open(). */
typedef struct
{
    dmac_request_t  request;       /**< Peripheral request, e.g. DMAC_REQUEST_MSIOF4_RX. */
    dmac_callback_t p_callback;    /**< Optional. If set, the channel interrupt (looked up
                                        from the instance + channel) is installed and the
                                        callback is called on transfer end / error. If NULL
                                        the channel is polled (R_DMAC_IsComplete()).       */
    void           *p_context;     /**< Passed back to the callback.              */
} dmac_cfg_t;

/** One transfer, passed to R_DMAC_Transfer(). */
typedef struct
{
    uintptr_t        src;          /**< Source address.                           */
    uintptr_t        dst;          /**< Destination address.                      */
    uint32_t         count;        /**< Number of units (1 - 0xFFFFFF).           */
    dmac_unit_t      unit;         /**< Unit size, address must be aligned to it. */
    dmac_addr_mode_t src_mode;
    dmac_addr_mode_t dst_mode;
} dmac_transfer_t;

/**
 * @brief Open a DMA channel (enables the controller clock on first use,
 *        resets the channel and installs the IRQ when a callback is given).
 * @retval DMAC_SUCCESS, DMAC_E_INVALID_PARAM, DMAC_E_ALREADY_OPEN, DMAC_E_HW_FAILURE
 */
int32_t R_DMAC_Open(dmac_id_t id, const dmac_cfg_t *p_cfg);

/**
 * @brief Start a transfer on an opened channel (non-blocking).
 *        Cache maintenance of the buffers is the caller's job.
 * @retval DMAC_SUCCESS, DMAC_E_INVALID_PARAM, DMAC_E_NOT_OPEN, DMAC_E_BUSY, DMAC_E_HW_FAILURE
 */
int32_t R_DMAC_Transfer(dmac_id_t id, const dmac_transfer_t *p_transfer);

/**
 * @brief Same as R_DMAC_Transfer, but in auto-request mode (CHCR.RS = 0100): the transfer starts at once and
 *        does not wait for a request from a peripheral (the request ID of the channel is not used).
 *        Used when the data is already waiting in the peripheral (CAN FD RX FIFO).
 * @retval DMAC_SUCCESS, DMAC_E_INVALID_PARAM, DMAC_E_NOT_OPEN, DMAC_E_BUSY, DMAC_E_HW_FAILURE
 */
int32_t R_DMAC_TransferAuto(dmac_id_t id, const dmac_transfer_t *p_transfer);

/**
 * @brief Polling helper: true when the last transfer finished (TE set, TCR == 0).
 *        In IRQ mode the flag is already cleared by the ISR; use the callback instead.
 */
bool R_DMAC_IsComplete(dmac_id_t id);

/** Print the registers (DMOR, CHCR, TCR, SAR, DAR, RS) of an opened channel. For debugging. */
void R_DMAC_DebugDump(dmac_id_t id, const char *tag);

/**
 * @brief Stop the channel, reset it and release the IRQ.
 * @retval DMAC_SUCCESS, DMAC_E_INVALID_PARAM, DMAC_E_NOT_OPEN, DMAC_E_TIMEOUT
 */
int32_t R_DMAC_Close(dmac_id_t id);

#ifdef __cplusplus
}
#endif

/** @} */

#endif /* DMAC_H */
