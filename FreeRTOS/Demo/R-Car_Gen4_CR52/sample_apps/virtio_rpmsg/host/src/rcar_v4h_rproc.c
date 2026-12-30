/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * Copyright (c) 2017 Xilinx, Inc.
 * Copyright (c) 2020, eForce Co., Ltd.
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file  rcar_v4h_rproc.c
 * @brief remoteproc_ops for the R-Car V4H CA76 <-> CR52 link, polling mode.
 *
 * Replaces rz_rproc.c from the RZ Multi-OS package.  No mailbox, no MHU, no
 * metal_irq: the peer is kicked by writing a flag in shared memory and
 * incoming kicks are found by polling a second flag.  This is the exact mirror
 * of drivers/virtio/remoteproc_rcar.c + platform_rcar.c on the CR52.
 *
 * The whole 1 MiB channel slice is exposed as a single metal_io_region, so
 * every physical address the CR52 can put in a vring descriptor resolves
 * through one lookup.  The RZ original split the window into a ctl and a shm
 * device; that split only existed because of the MHU register page.
 */

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <metal/atomic.h>
#include <metal/device.h>
#include <metal/io.h>
#include <openamp/remoteproc.h>

#include "openamp_rpmsg_cfg.h"
#include "platform_info.h"

/** Single physmap entry covers the whole slice; see metal_io_phys(). */
#define V4H_IO_PAGE_SHIFT  (sizeof(metal_phys_addr_t) * 8U)

/*----------------------------------------------------------------------------
 * Backends
 *--------------------------------------------------------------------------*/

/**
 * @brief  Map the channel slice through a UIO device.
 * @param  p_priv  Platform private data
 * @retval 0 on success, negative errno otherwise
 */
static int v4h_open_uio(struct remoteproc_priv *p_priv)
{
    struct metal_io_region *io;
    metal_phys_addr_t       pa;
    size_t                  size;
    int                     ret;

    ret = metal_device_open(CFG_UIO_BUS_NAME, p_priv->cfg.uio_name, &p_priv->dev);
    if (ret != 0) {
        LPERROR("metal_device_open(\"%s\", \"%s\") failed: %d",
                CFG_UIO_BUS_NAME, p_priv->cfg.uio_name, ret);
        LPERROR("  the name must match a directory in /sys/bus/platform/devices/");
        LPERROR("  check: ls /sys/bus/platform/devices/ | grep rpmsg");
        return ret;
    }

    io = metal_device_io_region(p_priv->dev, 0U);
    if (io == NULL) {
        LPERROR("UIO device \"%s\" exposes no I/O region", p_priv->cfg.uio_name);
        metal_device_close(p_priv->dev);
        p_priv->dev = NULL;
        return -ENODEV;
    }

    pa   = metal_io_phys(io, 0U);
    size = metal_io_region_size(io);

    if (pa != p_priv->slice_pa) {
        LPERROR("UIO device \"%s\" maps 0x%lx, expected 0x%lx for channel %u",
                p_priv->cfg.uio_name, (unsigned long)pa,
                (unsigned long)p_priv->slice_pa, p_priv->cfg.channel);
        metal_device_close(p_priv->dev);
        p_priv->dev = NULL;
        return -EINVAL;
    }

    if (size < p_priv->slice_size) {
        LPERROR("UIO device \"%s\" maps 0x%zx byte, need at least 0x%zx",
                p_priv->cfg.uio_name, size, p_priv->slice_size);
        metal_device_close(p_priv->dev);
        p_priv->dev = NULL;
        return -EINVAL;
    }

    p_priv->io = io;
    LPDEBUG("UIO \"%s\": pa 0x%lx size 0x%zx va %p",
            p_priv->cfg.uio_name, (unsigned long)pa, size, metal_io_virt(io, 0U));
    return 0;
}

/**
 * @brief  Map the channel slice through /dev/mem.
 * @param  p_priv  Platform private data
 * @retval 0 on success, negative errno otherwise
 * @note   Bring-up aid for when the UIO node is not in the device tree yet.
 *         Requires the region to sit outside System RAM, or CONFIG_STRICT_DEVMEM
 *         to be off.  O_SYNC gives an uncached mapping, which is what the CR52
 *         MPU attribute (Normal non-cacheable) expects.
 */
static int v4h_open_devmem(struct remoteproc_priv *p_priv)
{
    void *va;
    int   fd;
    int   err;

    fd = open(CFG_DEVMEM_PATH, O_RDWR | O_SYNC);
    if (fd < 0) {
        /* Latch errno before anything else can overwrite it. */
        err = errno;
        LPERROR("open(\"%s\") failed: %s", CFG_DEVMEM_PATH, strerror(err));
        return -err;
    }

    va = mmap(NULL, p_priv->slice_size, PROT_READ | PROT_WRITE, MAP_SHARED,
              fd, (off_t)p_priv->slice_pa);
    if (va == MAP_FAILED) {
        err = errno;
        LPERROR("mmap(0x%lx, 0x%zx) on %s failed: %s",
                (unsigned long)p_priv->slice_pa, p_priv->slice_size,
                CFG_DEVMEM_PATH, strerror(err));
        LPERROR("  CONFIG_STRICT_DEVMEM rejects mappings that overlap System RAM;");
        LPERROR("  the slice must be carved out with reserved-memory/no-map.");
        (void)close(fd);
        return -err;
    }

    p_priv->devmem_fd      = fd;
    p_priv->devmem_va      = va;
    p_priv->devmem_physmap = p_priv->slice_pa;

    metal_io_init(&p_priv->devmem_io, va, &p_priv->devmem_physmap,
                  p_priv->slice_size, V4H_IO_PAGE_SHIFT, 0U, NULL);

    p_priv->io = &p_priv->devmem_io;
    LPDEBUG("/dev/mem: pa 0x%lx size 0x%zx va %p",
            (unsigned long)p_priv->slice_pa, p_priv->slice_size, va);
    return 0;
}

/**
 * @brief Release whichever backend is open.
 * @param p_priv Platform private data
 */
static void v4h_close_backend(struct remoteproc_priv *p_priv)
{
    if (p_priv->dev != NULL) {
        metal_device_close(p_priv->dev);
        p_priv->dev = NULL;
    }

    if (p_priv->devmem_va != NULL) {
        (void)munmap(p_priv->devmem_va, p_priv->slice_size);
        p_priv->devmem_va = NULL;
    }

    if (p_priv->devmem_fd >= 0) {
        (void)close(p_priv->devmem_fd);
        p_priv->devmem_fd = -1;
    }

    p_priv->io = NULL;
}

/*----------------------------------------------------------------------------
 * remoteproc_ops
 *--------------------------------------------------------------------------*/

/**
 * @brief  Open the shared window and register it as the one remoteproc memory.
 * @param  rproc  remoteproc instance, already zeroed by remoteproc_init()
 * @param  ops    Operations table
 * @param  arg    struct remoteproc_priv *
 * @retval rproc on success, NULL on failure
 */
static struct remoteproc *
v4h_rproc_init(struct remoteproc *rproc, const struct remoteproc_ops *ops, void *arg)
{
    struct remoteproc_priv *p_priv = arg;
    int                     ret;

    if ((rproc == NULL) || (p_priv == NULL) || (ops == NULL)) {
        return NULL;
    }

    rproc->ops  = ops;
    rproc->priv = p_priv;

    ret = (p_priv->cfg.backend == V4H_BACKEND_UIO)
              ? v4h_open_uio(p_priv)
              : v4h_open_devmem(p_priv);
    if (ret != 0) {
        return NULL;
    }

    /*
     * pa == da on this platform: the CR52 runs without an MMU and puts raw
     * physical addresses in the vring descriptors and in fw_rsc_vdev_vring.da.
     */
    remoteproc_init_mem(&p_priv->mem, "rpmsg-slice",
                        p_priv->slice_pa, p_priv->slice_pa,
                        p_priv->slice_size, p_priv->io);
    remoteproc_add_mem(rproc, &p_priv->mem);

    p_priv->notify_tx_ofs = CFG_NOTIFY_TO_CR52_OFFSET;
    p_priv->notify_rx_ofs = CFG_NOTIFY_FROM_CR52_OFFSET;

    return rproc;
}

/**
 * @brief Close the shared window.
 * @param rproc remoteproc instance
 */
static void v4h_rproc_remove(struct remoteproc *rproc)
{
    struct remoteproc_priv *p_priv;

    if ((rproc == NULL) || (rproc->priv == NULL)) {
        return;
    }

    p_priv = rproc->priv;
    v4h_close_backend(p_priv);
}

/**
 * @brief  Resolve a physical or device address inside the shared window.
 * @param  rproc      remoteproc instance
 * @param  pa         [in,out] Physical address, may be NULL
 * @param  da         [in,out] Device address, may be NULL
 * @param  size       Requested size [byte]
 * @param  attribute  Unused on Linux
 * @param  io         [out] I/O region, may be NULL
 * @retval Virtual address, NULL when the range is outside the slice
 * @note   remoteproc_create_virtio() calls this with pa == NULL, so neither
 *         pointer may be dereferenced blindly.  The RZ original does exactly
 *         that and faults.
 */
static void *
v4h_rproc_mmap(struct remoteproc *rproc, metal_phys_addr_t *pa, metal_phys_addr_t *da,
               size_t size, unsigned int attribute, struct metal_io_region **io)
{
    struct remoteproc_priv *p_priv;
    metal_phys_addr_t       lpa;
    metal_phys_addr_t       lda;
    unsigned long           offset;

    (void)attribute;

    if ((rproc == NULL) || (rproc->priv == NULL)) {
        return NULL;
    }
    p_priv = rproc->priv;

    lpa = (pa != NULL) ? *pa : METAL_BAD_PHYS;
    lda = (da != NULL) ? *da : METAL_BAD_PHYS;

    if ((lpa == METAL_BAD_PHYS) && (lda == METAL_BAD_PHYS)) {
        return NULL;
    }
    if (lpa == METAL_BAD_PHYS) {
        lpa = lda;
    }
    if (lda == METAL_BAD_PHYS) {
        lda = lpa;
    }

    offset = metal_io_phys_to_offset(p_priv->io, lpa);
    if ((offset == METAL_BAD_OFFSET) || ((offset + size) > p_priv->slice_size)) {
        LPERROR("mmap 0x%lx + 0x%zx is outside channel %u (0x%lx + 0x%zx)",
                (unsigned long)lpa, size, p_priv->cfg.channel,
                (unsigned long)p_priv->slice_pa, p_priv->slice_size);
        return NULL;
    }

    if (pa != NULL) {
        *pa = lpa;
    }
    if (da != NULL) {
        *da = lda;
    }
    if (io != NULL) {
        *io = p_priv->io;
    }

    LPDEBUG("mmap pa 0x%lx -> offset 0x%lx, size 0x%zx",
            (unsigned long)lpa, offset, size);

    return metal_io_virt(p_priv->io, offset);
}

/**
 * @brief  Kick the CR52 by writing slice + 0x500.
 * @param  rproc  remoteproc instance
 * @param  id     Notify id, masked to 15 bit like rcar_proc_notify() does
 * @retval 0 on success, negative errno otherwise
 * @note   Called from virtqueue_kick() after the vring has been updated, so a
 *         release fence is required before the flag becomes visible.
 */
static int v4h_rproc_notify(struct remoteproc *rproc, uint32_t id)
{
    struct remoteproc_priv *p_priv;
    uint32_t                value;

    if ((rproc == NULL) || (rproc->priv == NULL)) {
        return -EINVAL;
    }
    p_priv = rproc->priv;

    if (p_priv->io == NULL) {
        return -ENODEV;
    }

    value = ((id & CFG_NOTIFY_ID_MASK) << 1U) | CFG_NOTIFY_KICK_BIT;

    /* Publish the vring update before the flag that advertises it. */
    atomic_thread_fence(memory_order_release);
    metal_io_write32(p_priv->io, p_priv->notify_tx_ofs, value);

    LPDEBUG("kick -> CR52, id %u, wrote 0x%08x at +0x%lx",
            id & CFG_NOTIFY_ID_MASK, value, p_priv->notify_tx_ofs);

    return 0;
}

int v4h_rproc_poll(struct remoteproc *rproc)
{
    struct remoteproc_priv *p_priv;
    uint32_t                flag;
    int                     ret;

    if ((rproc == NULL) || (rproc->priv == NULL)) {
        return -EINVAL;
    }
    p_priv = rproc->priv;

    if (p_priv->io == NULL) {
        return -ENODEV;
    }

    flag = metal_io_read32(p_priv->io, p_priv->notify_rx_ofs);
    if ((flag & CFG_NOTIFY_KICK_BIT) == 0U) {
        return 0;
    }

    /*
     * Clear before dispatching.  A kick raised while the VirtIO layer runs
     * then survives as a fresh flag instead of being swallowed by a clear
     * that happens afterwards.  The vring indices are the source of truth;
     * a redundant dispatch is harmless.
     */
    metal_io_write32(p_priv->io, p_priv->notify_rx_ofs, 0U);
    atomic_thread_fence(memory_order_acquire);

    LPDEBUG("kick <- CR52, read 0x%08x at +0x%lx", flag, p_priv->notify_rx_ofs);

    ret = remoteproc_get_notification(rproc, RSC_NOTIFY_ID_ANY);
    if (ret != 0) {
        LPERROR("remoteproc_get_notification failed: %d", ret);
        return ret;
    }

    return 1;
}

/**
 * Processor operations for the V4H CA76 side.  start/stop/shutdown stay NULL:
 * the CR52 boots independently from U-Boot and Linux only attaches to it.
 */
const struct remoteproc_ops v4h_rproc_ops = {
    .init       = v4h_rproc_init,
    .remove     = v4h_rproc_remove,
    .mmap       = v4h_rproc_mmap,
    .handle_rsc = NULL,
    .config     = NULL,
    .start      = NULL,
    .stop       = NULL,
    .shutdown   = NULL,
    .notify     = v4h_rproc_notify,
};
