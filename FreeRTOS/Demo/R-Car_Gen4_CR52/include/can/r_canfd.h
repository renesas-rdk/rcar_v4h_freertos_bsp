/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef R_CANFD_H
#define R_CANFD_H

/**
 * @defgroup CANFD_Module CAN-FD Module
 * @{
 * @brief This module provides functions to configure and use the R-Car V4H CAN-FD controller.
 *
 * The driver is interrupt based: the calling task sleeps on a semaphore that is given by the
 * RX FIFO interrupt (R_CANFD_Receive) or the TX buffer interrupt (R_CANFD_Send).
 * Each channel uses one RX FIFO (accepting every frame) and TX buffer 0 of the channel.
 * The channel can run in normal mode or in one of the loopback test modes.
 *
 * Optional DMA receive (canfd_cfg_t.use_dma = true): R_CANFD_Receive keeps the same call and behavior, but the
 * RX FIFO window is copied by the DMAC instead of being read by the CPU. Only the receive side supports DMA
 * (the DMAC has no CAN FD TX request). The frame size is not limited. See "RX by DMA" in r_canfd.c for details.
 */

#ifdef __cplusplus
extern "C" {
#endif

/***********************************************************************************************************************
 * Includes
 **********************************************************************************************************************/
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "device_cfg.h"

/***********************************************************************************************************************
 * Typedef definitions
 **********************************************************************************************************************/
/**
 * @brief Channel operating mode.
 */
typedef enum e_canfd_mode
{
    CANFD_MODE_NORMAL            = 0, ///< Normal communication on CANH/CANL.
    CANFD_MODE_EXTERNAL_LOOPBACK = 1, ///< Frame goes out of the TX pin, but is received internally (no ACK needed).
    CANFD_MODE_INTERNAL_LOOPBACK = 2  ///< Frame stays inside the controller (TX pin idle).
} canfd_mode_t;

/**
 * @brief CAN-FD channel configuration.
 */
typedef struct st_canfd_cfg
{
    uint32_t     nominal_bitrate;     ///< Nominal bit rate in bit/s (e.g. 500000).
    uint32_t     data_bitrate;        ///< Data bit rate in bit/s. 0 = classical CAN only.
    canfd_mode_t mode;                ///< Channel operating mode.
    uint32_t     clock_hz;            ///< CAN-FD clock in Hz. 0 = CANFD_DEFAULT_CLOCK_HZ.
    bool         use_dma;             ///< true = R_CANFD_Receive copies the frame from the RX FIFO with the DMAC
                                      ///<        (transfer-end interrupt wakes the task). false = CPU reads (default).
} canfd_cfg_t;

/**
 * @brief CAN / CAN-FD frame.
 */
typedef struct st_canfd_frame
{
    uint32_t id;                      ///< 11-bit or 29-bit identifier.
    bool     extended;                ///< true = 29-bit identifier.
    bool     fd;                      ///< true = CAN-FD frame.
    bool     brs;                     ///< true = switch to data bit rate (CAN-FD frame only).
    uint8_t  len;                     ///< Number of data bytes (0-8, or up to 64 for CAN-FD).
    uint8_t  data[CANFD_MAX_PAYLOAD]; ///< Data bytes.
} canfd_frame_t;

/**
 * @brief CAN-FD instance control structure. DO NOT INITIALIZE.
 */
typedef struct st_canfd_instance_ctrl
{
    uint32_t           channel;       ///< Channel number.
    uintptr_t          base_addr;     ///< Base register address.
    canfd_cfg_t        cfg;           ///< Copy of the configuration.
    bool               is_open;       ///< Flag to determine if the channel is open.
} canfd_instance_ctrl_t;

/***********************************************************************************************************************
 * Public APIs
 **********************************************************************************************************************/
/**
 * @brief Open a CAN-FD channel and put it in communication mode.
 *
 * The first opened channel also initializes the shared CAN-FD unit (clock, reset, global setup).
 *
 * @param[in]  channel  - Channel number (0 to CANFD_MAX_CHANNELS - 1).
 * @param[in]  p_cfg    - Pointer to the configuration.
 * @param[out] pp_ctrl  - Pointer to receive the control structure of the channel.
 *
 * @retval 0 if successful.
 */
int32_t R_CANFD_Open(uint32_t channel, const canfd_cfg_t * const p_cfg, canfd_instance_ctrl_t ** const pp_ctrl);

/**
 * @brief Close a CAN-FD channel. The last closed channel puts the CAN-FD unit back in reset.
 *
 * @param[in]  p_ctrl - Pointer to the control structure returned by R_CANFD_Open.
 *
 * @retval 0 if successful.
 */
int32_t R_CANFD_Close(canfd_instance_ctrl_t * const p_ctrl);

/**
 * @brief Send one frame and wait until the transmission is finished.
 *
 * @param[in]  p_ctrl     - Pointer to the control structure.
 * @param[in]  p_frame    - Frame to send.
 * @param[in]  timeout_ms - Time to wait for the transmission to complete.
 *
 * @retval 0 if successful, -2 if the transmission did not complete (the request is aborted).
 */
int32_t R_CANFD_Send(canfd_instance_ctrl_t * const p_ctrl, const canfd_frame_t * const p_frame, uint32_t timeout_ms);

/**
 * @brief Receive one frame from the channel RX FIFO.
 *        With canfd_cfg_t.use_dma = true the FIFO window is copied by the DMAC (same result, less CPU work).
 *
 * @param[in]  p_ctrl     - Pointer to the control structure.
 * @param[out] p_frame    - Buffer to store the received frame.
 * @param[in]  timeout_ms - Time to wait for a frame. 0 = do not wait.
 *
 * @retval 0 if successful, -2 if no frame was received in time, -5 if the DMAC reported an error (use_dma only).
 */
int32_t R_CANFD_Receive(canfd_instance_ctrl_t * const p_ctrl, canfd_frame_t * const p_frame, uint32_t timeout_ms);

/**
 * @brief Print the main registers of a channel (debug aid). Does nothing when CANFD_DEBUG is 0.
 *
 * @param[in]  p_ctrl - Pointer to the control structure returned by R_CANFD_Open.
 * @param[in]  what   - Text printed in front of the dump.
 */
void R_CANFD_DebugDump(const canfd_instance_ctrl_t * const p_ctrl, const char * const what);

#ifdef __cplusplus
}
#endif

/** @} */ // end of CANFD_Module

#endif /* R_CANFD_H */
