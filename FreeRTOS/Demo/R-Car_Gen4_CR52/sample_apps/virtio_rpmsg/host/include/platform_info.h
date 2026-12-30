/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * Copyright (c) 2017 Xilinx, Inc.
 * Copyright (c) 2020, eForce Co., Ltd.
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file  platform_info.h
 * @brief Platform glue between OpenAMP and the R-Car V4H CR52 <-> CA76 link.
 *
 * Ported from meta-rz-multi-os/meta-rzg3l/recipes-example/rpmsg-sample.  The
 * mailbox/MHU transport of the RZ original is replaced by two shared-memory
 * kick flags; see openamp_rpmsg_cfg.h for the contract.
 */

#ifndef PLATFORM_INFO_H
#define PLATFORM_INFO_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include <metal/io.h>
#include <metal/device.h>
#include <openamp/remoteproc.h>
#include <openamp/rpmsg.h>

#include "openamp_rpmsg_cfg.h"

#if defined __cplusplus
extern "C" {
#endif

/** Verbose trace, enabled with -v. */
extern int g_verbose;

#define LPRINTF(fmt, ...)  printf(fmt "\n", ##__VA_ARGS__)
#define LPERROR(fmt, ...)  fprintf(stderr, "ERROR: " fmt "\n", ##__VA_ARGS__)
#define LPDEBUG(fmt, ...)  do { if (g_verbose) printf("  [dbg] " fmt "\n", ##__VA_ARGS__); } while (0)

/** @brief Which libmetal backend maps the shared window. */
typedef enum {
    V4H_BACKEND_UIO = 0,    /**< /dev/uioN through uio_pdrv_genirq */
    V4H_BACKEND_DEVMEM,     /**< /dev/mem, for bring-up before the DT node exists */
} e_v4h_backend_t;

/** @brief Options resolved from the command line, consumed by platform_init(). */
typedef struct {
    unsigned int    channel;     /**< channel index, 0..CFG_CH_MAX-1 */
    e_v4h_backend_t backend;     /**< how to map the slice */
    const char     *uio_name;    /**< platform device name, V4H_BACKEND_UIO only */
    long            poll_us;     /**< [us] sleep between poll iterations */
} st_v4h_platform_cfg_t;

/**
 * @brief Private data of the V4H remoteproc instance.
 * @note  Owned by platform_info.c, manipulated by rcar_v4h_rproc.c.
 */
struct remoteproc_priv {
    st_v4h_platform_cfg_t   cfg;

    metal_phys_addr_t       slice_pa;      /**< resource-table physical address */
    size_t                  slice_size;    /**< [byte] */

    /* V4H_BACKEND_UIO */
    struct metal_device    *dev;

    /* V4H_BACKEND_DEVMEM */
    int                     devmem_fd;
    void                   *devmem_va;
    metal_phys_addr_t       devmem_physmap;
    struct metal_io_region  devmem_io;

    struct metal_io_region *io;            /**< active region, covers the whole slice */
    struct remoteproc_mem   mem;           /**< the single region handed to OpenAMP */

    unsigned long           notify_tx_ofs; /**< slice + 0x500, written by Linux */
    unsigned long           notify_rx_ofs; /**< slice + 0x504, polled by Linux */
};

/** remoteproc_ops implemented in rcar_v4h_rproc.c. */
extern const struct remoteproc_ops v4h_rproc_ops;

/**
 * @brief  Poll the CR52 -> Linux kick flag and dispatch into the VirtIO layer.
 * @param  rproc  remoteproc instance
 * @retval 1   A kick was pending and has been dispatched
 * @retval 0   Nothing to do
 * @retval <0  Error
 * @note   The flag is cleared before dispatching, so a kick that arrives while
 *         the VirtIO layer is running is not lost.
 */
int v4h_rproc_poll(struct remoteproc *rproc);

/* --------------------------------------------------------------------------
 * Platform API, same shape as the OpenAMP sample applications use.
 * ----------------------------------------------------------------------- */

/**
 * @brief  Open the shared window and attach to the CR52-owned resource table.
 * @param  p_cfg      Resolved command-line options
 * @param  pp_rproc   [out] Created remoteproc instance
 * @retval 0  Success
 * @retval <0 negative errno; a message has been printed
 */
int platform_init(const st_v4h_platform_cfg_t *p_cfg, struct remoteproc **pp_rproc);

/**
 * @brief  Create the RPMsg VirtIO device in the driver (host) role.
 * @param  rproc       remoteproc instance
 * @param  vdev_index  VirtIO device index in the resource table, always 0 here
 * @param  rst_cb      VirtIO reset callback, may be NULL
 * @param  ns_bind_cb  Name-service announcement callback, may be NULL
 * @retval Pointer to the RPMsg device, NULL on failure
 * @note   Sets VIRTIO_CONFIG_STATUS_DRIVER_OK, which is what releases the CR52
 *         from rpmsg_virtio_wait_remote_ready().
 */
struct rpmsg_device *
platform_create_rpmsg_vdev(struct remoteproc *rproc, unsigned int vdev_index,
                           void (*rst_cb)(struct virtio_device *vdev),
                           rpmsg_ns_bind_cb ns_bind_cb);

/**
 * @brief  One poll iteration followed by the configured sleep.
 * @param  rproc  remoteproc instance
 * @retval Result of v4h_rproc_poll()
 */
int platform_poll(struct remoteproc *rproc);

/**
 * @brief  Clear the vdev status byte so a later run starts from a known state.
 * @param  rproc  remoteproc instance
 * @note   The CR52 still has to be restarted between runs: its vring indices
 *         are not reset by this.
 */
void platform_reset_vdev_status(struct remoteproc *rproc);

/**
 * @brief  Tear down the RPMsg VirtIO device.
 * @param  rproc  remoteproc instance
 * @param  rpdev  RPMsg device returned by platform_create_rpmsg_vdev()
 */
void platform_release_rpmsg_vdev(struct remoteproc *rproc, struct rpmsg_device *rpdev);

/**
 * @brief  Release the remoteproc instance and unmap the shared window.
 * @param  rproc  remoteproc instance, may be NULL
 */
void platform_cleanup(struct remoteproc *rproc);

/**
 * @brief  Print the resolved shared-memory contract.
 * @param  rproc  remoteproc instance
 * @note   Mirrors what virtio_rpmsg_echo prints on the CR52 console, so the two
 *         logs can be diffed line by line.
 */
void platform_dump_contract(struct remoteproc *rproc);

/* helper.c */
int  init_system(void);
void cleanup_system(void);

#if defined __cplusplus
}
#endif

#endif /* PLATFORM_INFO_H */
