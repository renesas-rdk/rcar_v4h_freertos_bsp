/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file  openamp_rpmsg_cfg.h
 * @brief Shared-memory contract between the R-Car V4H CR52 and CA76.
 *
 * Every constant here mirrors the CR52 side.  The authoritative copies live in
 * the FreeRTOS BSP and must not diverge:
 *
 *   common/include/v4h/device_memory_map.h  - slice base, offsets, flag offset
 *   drivers/virtio/rsc_table.c              - vring align / descriptor count
 *   sample_apps/virtio_rpmsg/virtio_rpmsg_echo.c - service name
 *
 * @note This header is deliberately free of any OpenAMP include so it can be
 *       read by scripts and by people who only need the memory map.
 */

#ifndef OPENAMP_RPMSG_CFG_H
#define OPENAMP_RPMSG_CFG_H

/*----------------------------------------------------------------------------
 * Channel slices
 *
 * Each channel owns one CFG_CH_SLICE_SIZE-aligned slice of the CR<->CA window.
 * The slice base IS the channel's resource-table address:
 *
 *   ch0 : 0x96600000    ch1 : 0x96700000    ch2 : 0x96800000
 *
 *   + 0x00000  resource table
 *   + 0x00500  kick flag  Linux -> CR52
 *   + 0x00504  kick flag  CR52  -> Linux
 *   + 0x10000  vring 0, CR52 -> Linux   (Linux RX)
 *   + 0x20000  vring 1, Linux -> CR52   (Linux TX)
 *   + 0x30000  RPMsg buffer pool, 0x40000 byte
 *--------------------------------------------------------------------------*/
#define CFG_CH_MAX                  (3U)            /**< channels the CR52 linker reserves [count] */
#define CFG_CH_SLICE_BASE           (0x96600000UL)  /**< channel 0 slice base [byte address] */
#define CFG_CH_SLICE_SIZE           (0x00100000UL)  /**< per-channel slice size [byte] */

/** @brief Slice base address of a channel. */
#define CFG_CH_SLICE_PA(ch)         (CFG_CH_SLICE_BASE + ((unsigned long)(ch) * CFG_CH_SLICE_SIZE))

#define CFG_NOTIFY_FLAG_OFFSET      (0x00000500UL)  /**< [byte] from slice base */
#define CFG_NOTIFY_TO_CR52_OFFSET   (CFG_NOTIFY_FLAG_OFFSET)          /**< Linux writes, CR52 polls+clears */
#define CFG_NOTIFY_FROM_CR52_OFFSET (CFG_NOTIFY_FLAG_OFFSET + 4UL)    /**< CR52 writes, Linux polls+clears */

#define CFG_VRING_TX_OFFSET         (0x00010000UL)  /**< [byte] vring 0, CR52 -> Linux */
#define CFG_VRING_RX_OFFSET         (0x00020000UL)  /**< [byte] vring 1, Linux -> CR52 */
#define CFG_RPMSG_BUF_OFFSET        (0x00030000UL)  /**< [byte] RPMsg buffer pool */
#define CFG_RPMSG_BUF_SIZE          (0x00040000UL)  /**< [byte] 2 x 256 descriptors x 512 */

/*----------------------------------------------------------------------------
 * Kick flag encoding, identical in both directions:
 *   bit 0     kick pending; the reader clears the whole word
 *   bit 15:1  notify id
 * rcar_proc_notify() on the CR52 masks the id with 0x7FFF, so do the same.
 *--------------------------------------------------------------------------*/
#define CFG_NOTIFY_ID_MASK          (0x7FFFU)
#define CFG_NOTIFY_KICK_BIT         (0x1U)

/*----------------------------------------------------------------------------
 * VirtIO / RPMsg parameters.  Must equal drivers/virtio/rsc_table.c.
 *--------------------------------------------------------------------------*/
#define CFG_VRING_ALIGN             (0x1000U)       /**< [byte] */
#define CFG_VRING_NUM_DESC          (256U)          /**< descriptors per vring [count] */
#define CFG_VDEV_NOTIFY_ID          (31U)
#define CFG_VRING0_NOTIFY_ID        (1U)
#define CFG_VRING1_NOTIFY_ID        (2U)
#define CFG_VIRTIO_ID_RPMSG         (7U)

/** RPMSG_BUFFER_SIZE (512) minus sizeof(struct rpmsg_hdr) (16). */
#define CFG_RPMSG_MAX_PAYLOAD       (496)

/*----------------------------------------------------------------------------
 * Application defaults, all overridable from the command line.
 *--------------------------------------------------------------------------*/
#define CFG_RPMSG_SVC_NAME          "rpmsg-client-sample"
#define CFG_LOCAL_EPT_ADDR          (0x400U)        /**< matches what the CR52 sample prints */
#define CFG_POLL_PERIOD_US          (100L)          /**< [us] between poll iterations */
#define CFG_EPT_READY_TIMEOUT_MS    (10000L)        /**< [ms] waiting for the CR52 announcement */
#define CFG_REPLY_TIMEOUT_MS        (2000L)         /**< [ms] waiting for one echo reply */
#define CFG_SEND_INTERVAL_MS        (100L)          /**< [ms] gap between consecutive sends */

/** libmetal bus the UIO device lives on. */
#define CFG_UIO_BUS_NAME            "platform"
/** Default UIO platform-device name for channel 0; see dts/r8a779g0-rpmsg-uio.dtsi. */
#define CFG_UIO_DEV_NAME0           "96600000.rpmsg-shm"
/** Fallback backend when no UIO node is available yet. */
#define CFG_DEVMEM_PATH             "/dev/mem"

#endif /* OPENAMP_RPMSG_CFG_H */
