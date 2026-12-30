/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * Copyright (c) 2017 Xilinx, Inc.
 * Copyright (c) 2020, eForce Co., Ltd.
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file  platform_info.c
 * @brief Attach the Linux side to the CR52-owned OpenAMP instance.
 *
 * Differences from the RZ Multi-OS original this was ported from:
 *   - Linux does not create or copy a resource table.  The CR52 materialises
 *     it in shared RAM from init_resource_table(); Linux only parses it.
 *   - One memory region instead of rsc/ctl/shm/mhu.
 *   - The IRQ-driven wait loop is replaced by flag polling.
 *   - Single channel, single service.  The RZ two-channel menu is gone.
 */

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <metal/alloc.h>
#include <metal/atomic.h>
#include <metal/io.h>
#include <metal/utilities.h>
#include <openamp/remoteproc.h>
#include <openamp/rpmsg_virtio.h>
#include <openamp/virtio.h>

#include "openamp_rpmsg_cfg.h"
#include "platform_info.h"
#include "rsc_table.h"

int g_verbose = 0;

/** Shared buffer pool descriptor; must outlive rpmsg_init_vdev(). */
static struct rpmsg_virtio_shm_pool s_shpool;

/**
 * @brief  Sanity check the table the CR52 placed in shared memory.
 * @param  p_table   Mapped resource table
 * @param  slice_pa  Channel slice base [byte address]
 * @retval 0 when the table looks like the one drivers/virtio/rsc_table.c writes
 * @retval -EINVAL otherwise; a diagnostic has been printed
 * @note   Without this a stale or absent table shows up much later as an
 *         unexplained NULL from remoteproc_create_virtio().
 */
static int v4h_validate_rsc_table(const struct remote_resource_table *p_table,
                                  metal_phys_addr_t                   slice_pa)
{
    const struct fw_rsc_vdev *p_vdev   = &p_table->rpmsg_vdev;
    metal_phys_addr_t         vring0_pa = slice_pa + CFG_VRING_TX_OFFSET;
    metal_phys_addr_t         vring1_pa = slice_pa + CFG_VRING_RX_OFFSET;
    int                       ok        = 1;

    if (p_table->version != 1U) {
        LPERROR("resource table version is %u, expected 1", p_table->version);
        ok = 0;
    }

    if ((p_table->num == 0U) || (p_table->num > NO_RESOURCE_ENTRIES)) {
        LPERROR("resource table declares %u entries, expected 1", p_table->num);
        ok = 0;
    }

    if (p_table->offset[0] != offsetof(struct remote_resource_table, rpmsg_vdev)) {
        LPERROR("offset[0] is %u, expected %zu - layout mismatch with the CR52",
                p_table->offset[0],
                offsetof(struct remote_resource_table, rpmsg_vdev));
        ok = 0;
    }

    if (p_vdev->type != RSC_VDEV) {
        LPERROR("first resource is type %u, expected RSC_VDEV (%u)",
                p_vdev->type, (unsigned int)RSC_VDEV);
        ok = 0;
    }

    if (p_vdev->id != CFG_VIRTIO_ID_RPMSG) {
        LPERROR("vdev id is %u, expected %u (VIRTIO_ID_RPMSG)",
                p_vdev->id, CFG_VIRTIO_ID_RPMSG);
        ok = 0;
    }

    if (p_vdev->num_of_vrings != 2U) {
        LPERROR("vdev declares %u vrings, expected 2", p_vdev->num_of_vrings);
        ok = 0;
    }

    if ((p_vdev->dfeatures & (1U << VIRTIO_RPMSG_F_NS)) == 0U) {
        LPERROR("vdev does not advertise VIRTIO_RPMSG_F_NS (dfeatures 0x%x);"
                " the CR52 announcement would never bind", p_vdev->dfeatures);
        ok = 0;
    }

    if (p_table->rpmsg_vring0.da != (uint32_t)vring0_pa) {
        LPERROR("vring0 da is 0x%x, expected 0x%lx",
                p_table->rpmsg_vring0.da, (unsigned long)vring0_pa);
        ok = 0;
    }

    if (p_table->rpmsg_vring1.da != (uint32_t)vring1_pa) {
        LPERROR("vring1 da is 0x%x, expected 0x%lx",
                p_table->rpmsg_vring1.da, (unsigned long)vring1_pa);
        ok = 0;
    }

    if (p_table->rpmsg_vring0.align != CFG_VRING_ALIGN) {
        LPERROR("vring0 align is %u, expected %u",
                p_table->rpmsg_vring0.align, CFG_VRING_ALIGN);
        ok = 0;
    }

    if (p_table->rpmsg_vring0.num != CFG_VRING_NUM_DESC) {
        LPERROR("vring0 has %u descriptors, expected %u",
                p_table->rpmsg_vring0.num, CFG_VRING_NUM_DESC);
        ok = 0;
    }

    if (ok == 0) {
        LPERROR("the CR52 has not published a usable resource table at 0x%lx.",
                (unsigned long)slice_pa);
        LPERROR("  Boot the CR52 first and let R_VIRTIO_BE_Create() run,");
        LPERROR("  and make sure both sides use the same channel index.");
        return -EINVAL;
    }

    return 0;
}

int platform_init(const st_v4h_platform_cfg_t *p_cfg, struct remoteproc **pp_rproc)
{
    struct remoteproc            *p_rproc = NULL;
    struct remoteproc_priv       *p_priv  = NULL;
    struct remote_resource_table *p_table;
    int                           ret;

    if ((p_cfg == NULL) || (pp_rproc == NULL)) {
        return -EINVAL;
    }

    if (p_cfg->channel >= CFG_CH_MAX) {
        LPERROR("channel %u is out of range, the CR52 linker reserves 0..%u",
                p_cfg->channel, CFG_CH_MAX - 1U);
        return -EINVAL;
    }

    p_priv = metal_allocate_memory(sizeof(*p_priv));
    if (p_priv == NULL) {
        return -ENOMEM;
    }
    (void)memset(p_priv, 0, sizeof(*p_priv));

    p_priv->cfg        = *p_cfg;
    p_priv->slice_pa   = (metal_phys_addr_t)CFG_CH_SLICE_PA(p_cfg->channel);
    p_priv->slice_size = (size_t)CFG_CH_SLICE_SIZE;
    p_priv->devmem_fd  = -1;

    p_rproc = metal_allocate_memory(sizeof(*p_rproc));
    if (p_rproc == NULL) {
        metal_free_memory(p_priv);
        return -ENOMEM;
    }

    /* remoteproc_init() zeroes the instance and then calls v4h_rproc_init(). */
    if (remoteproc_init(p_rproc, &v4h_rproc_ops, p_priv) == NULL) {
        LPERROR("remoteproc_init failed");
        metal_free_memory(p_rproc);
        metal_free_memory(p_priv);
        return -ENODEV;
    }

    /* The table sits at the very start of the slice. */
    p_table = metal_io_virt(p_priv->io, 0U);
    if (p_table == NULL) {
        LPERROR("cannot reach the resource table through the mapped region");
        ret = -ENODEV;
        goto err;
    }

    ret = v4h_validate_rsc_table(p_table, p_priv->slice_pa);
    if (ret != 0) {
        goto err;
    }

    ret = remoteproc_set_rsc_table(p_rproc, (struct resource_table *)p_table,
                                   sizeof(*p_table));
    if (ret != 0) {
        LPERROR("remoteproc_set_rsc_table failed: %d", ret);
        goto err;
    }

    LPDEBUG("attached to the CR52 resource table at 0x%lx (%zu byte)",
            (unsigned long)p_priv->slice_pa, sizeof(*p_table));

    *pp_rproc = p_rproc;
    return 0;

err:
    (void)remoteproc_remove(p_rproc);
    metal_free_memory(p_rproc);
    metal_free_memory(p_priv);
    return ret;
}

struct rpmsg_device *
platform_create_rpmsg_vdev(struct remoteproc *rproc, unsigned int vdev_index,
                           void (*rst_cb)(struct virtio_device *vdev),
                           rpmsg_ns_bind_cb ns_bind_cb)
{
    struct remoteproc_priv     *p_priv;
    struct rpmsg_virtio_device *p_rpvdev;
    struct virtio_device       *p_vdev;
    struct metal_io_region     *p_shbuf_io;
    metal_phys_addr_t           shbuf_pa;
    void                       *p_shbuf;
    int                         ret;

    if ((rproc == NULL) || (rproc->priv == NULL)) {
        return NULL;
    }
    p_priv = rproc->priv;

    p_rpvdev = metal_allocate_memory(sizeof(*p_rpvdev));
    if (p_rpvdev == NULL) {
        return NULL;
    }
    (void)memset(p_rpvdev, 0, sizeof(*p_rpvdev));

    /*
     * VIRTIO_DEV_DRIVER is not negotiable: the CR52 takes VIRTIO_DEV_DEVICE in
     * R_VIRTIO_BE_Create() and parks in rpmsg_virtio_wait_remote_ready() until
     * this side sets DRIVER_OK, which rpmsg_init_vdev() does below.
     */
    LPDEBUG("remoteproc_create_virtio(index %u, role driver)", vdev_index);
    p_vdev = remoteproc_create_virtio(rproc, (int)vdev_index, VIRTIO_DEV_DRIVER, rst_cb);
    if (p_vdev == NULL) {
        LPERROR("remoteproc_create_virtio failed");
        LPERROR("  usually a vring da outside the slice, or a layout mismatch");
        metal_free_memory(p_rpvdev);
        return NULL;
    }

    shbuf_pa   = p_priv->slice_pa + CFG_RPMSG_BUF_OFFSET;
    p_shbuf_io = remoteproc_get_io_with_pa(rproc, shbuf_pa);
    if (p_shbuf_io == NULL) {
        LPERROR("no I/O region covers the buffer pool at 0x%lx",
                (unsigned long)shbuf_pa);
        goto err;
    }

    p_shbuf = metal_io_phys_to_virt(p_shbuf_io, shbuf_pa);
    if (p_shbuf == NULL) {
        LPERROR("cannot translate the buffer pool address 0x%lx",
                (unsigned long)shbuf_pa);
        goto err;
    }

    /*
     * Size and base are fixed by the CR52: platform_rcar.c derives them from
     * the same slice base.  A pool that starts below slice + 0x30000 overlaps
     * vring 1 and the link goes silent with no diagnostic.
     */
    LPDEBUG("shm pool pa 0x%lx va %p size 0x%lx",
            (unsigned long)shbuf_pa, p_shbuf, CFG_RPMSG_BUF_SIZE);
    rpmsg_virtio_init_shm_pool(&s_shpool, p_shbuf, (size_t)CFG_RPMSG_BUF_SIZE);

    ret = rpmsg_init_vdev(p_rpvdev, p_vdev, ns_bind_cb, p_shbuf_io, &s_shpool);
    if (ret != 0) {
        LPERROR("rpmsg_init_vdev failed: %d", ret);
        if (ret == RPMSG_ERR_NO_BUFF) {
            LPERROR("  the buffer pool cannot back %u descriptors of %u byte",
                    CFG_VRING_NUM_DESC, RPMSG_BUFFER_SIZE);
        }
        goto err;
    }

    LPDEBUG("DRIVER_OK is set; the CR52 back end is released");

    return rpmsg_virtio_get_rpmsg_device(p_rpvdev);

err:
    platform_reset_vdev_status(rproc);
    remoteproc_remove_virtio(rproc, p_vdev);
    metal_free_memory(p_rpvdev);
    return NULL;
}

int platform_poll(struct remoteproc *rproc)
{
    struct remoteproc_priv *p_priv;
    struct timespec         ts;
    int                     ret;

    if ((rproc == NULL) || (rproc->priv == NULL)) {
        return -EINVAL;
    }
    p_priv = rproc->priv;

    ret = v4h_rproc_poll(rproc);

    if (p_priv->cfg.poll_us > 0L) {
        ts.tv_sec  = p_priv->cfg.poll_us / 1000000L;
        ts.tv_nsec = (p_priv->cfg.poll_us % 1000000L) * 1000L;
        (void)nanosleep(&ts, NULL);
    }

    return ret;
}

void platform_reset_vdev_status(struct remoteproc *rproc)
{
    struct remote_resource_table *p_table;

    if ((rproc == NULL) || (rproc->rsc_table == NULL)) {
        return;
    }

    p_table                   = rproc->rsc_table;
    p_table->rpmsg_vdev.status = 0U;
    atomic_thread_fence(memory_order_release);
}

void platform_release_rpmsg_vdev(struct remoteproc *rproc, struct rpmsg_device *rpdev)
{
    struct rpmsg_virtio_device *p_rpvdev;

    if ((rproc == NULL) || (rpdev == NULL)) {
        return;
    }

    p_rpvdev = metal_container_of(rpdev, struct rpmsg_virtio_device, rdev);

    /*
     * Clear DRIVER_OK before tearing the queues down, so the CR52 sees the
     * driver go away rather than finding half-dismantled vrings.
     */
    platform_reset_vdev_status(rproc);

    rpmsg_deinit_vdev(p_rpvdev);
    remoteproc_remove_virtio(rproc, p_rpvdev->vdev);
    metal_free_memory(p_rpvdev);
}

void platform_cleanup(struct remoteproc *rproc)
{
    void *p_priv;

    if (rproc == NULL) {
        return;
    }

    p_priv = rproc->priv;
    (void)remoteproc_remove(rproc);
    metal_free_memory(p_priv);
    metal_free_memory(rproc);
}

void platform_dump_contract(struct remoteproc *rproc)
{
    const struct remoteproc_priv *p_priv;
    unsigned long                 base;

    if ((rproc == NULL) || (rproc->priv == NULL)) {
        return;
    }

    p_priv = rproc->priv;
    base   = (unsigned long)p_priv->slice_pa;

    LPRINTF("channel %u shared-memory contract:", p_priv->cfg.channel);
    if (p_priv->cfg.backend == V4H_BACKEND_UIO) {
        LPRINTF("  backend         uio \"%s\"", p_priv->cfg.uio_name);
    } else {
        LPRINTF("  backend         %s", CFG_DEVMEM_PATH);
    }
    LPRINTF("  resource table  0x%08lx", base);
    LPRINTF("  kick Linux->CR  0x%08lx  (CR52 polls and clears)",
            base + CFG_NOTIFY_TO_CR52_OFFSET);
    LPRINTF("  kick CR->Linux  0x%08lx  (Linux polls and clears)",
            base + CFG_NOTIFY_FROM_CR52_OFFSET);
    LPRINTF("  vring 0         0x%08lx  (CR52 -> Linux)", base + CFG_VRING_TX_OFFSET);
    LPRINTF("  vring 1         0x%08lx  (Linux -> CR52)", base + CFG_VRING_RX_OFFSET);
    LPRINTF("  buffer pool     0x%08lx + 0x%lx",
            base + CFG_RPMSG_BUF_OFFSET, CFG_RPMSG_BUF_SIZE);
}
