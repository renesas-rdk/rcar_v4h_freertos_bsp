/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * Copyright (c) 2015 Xilinx, Inc.
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file  rsc_table.h
 * @brief Resource-table layout, byte-identical to the CR52 definition.
 *
 * The CR52 owns the table: R_VIRTIO_BE_Create() -> init_resource_table()
 * materialises it in shared RAM.  Linux never writes it except for the vdev
 * status byte, which the virtio driver role owns.  This header exists only so
 * the Linux side agrees on the layout and the size.
 *
 * @warning Do NOT copy this struct from the RZ Multi-OS package.  That version
 *          declares offset[1] and is not packed, which shifts fw_rsc_vdev by
 *          28 byte and makes the link fail silently.  The authoritative copy is
 *          FreeRTOS/Demo/R-Car_Gen4_CR52/drivers/virtio/rsc_table.h.
 */

#ifndef RSC_TABLE_H
#define RSC_TABLE_H

#include <stddef.h>
#include <openamp/open_amp.h>

#include "openamp_rpmsg_cfg.h"

#if defined __cplusplus
extern "C" {
#endif

/** Must equal NO_RESOURCE_ENTRIES in drivers/virtio/rsc_table.h. */
#define NO_RESOURCE_ENTRIES 8

/**
 * @brief Resource table as laid out by the CR52.
 * @note  packed + aligned(0x100) is part of the ABI, not cosmetic.
 */
struct remote_resource_table {
    unsigned int             version;
    unsigned int             num;
    unsigned int             reserved[2];
    unsigned int             offset[NO_RESOURCE_ENTRIES];
    /* rpmsg vdev entry */
    struct fw_rsc_vdev       rpmsg_vdev;
    struct fw_rsc_vdev_vring rpmsg_vring0;
    struct fw_rsc_vdev_vring rpmsg_vring1;
} __attribute__((packed, aligned(0x100)));

/*
 * Catch an ABI drift at compile time rather than as a silent link failure.
 * 4 + 4 + 8 + 32 + 28 + 20 + 20 = 116, rounded up to the 0x100 alignment.
 */
#define RSC_TABLE_SIZE 0x100

_Static_assert(sizeof(struct fw_rsc_vdev) == 28,
               "fw_rsc_vdev layout differs from the CR52 build");
_Static_assert(sizeof(struct fw_rsc_vdev_vring) == 20,
               "fw_rsc_vdev_vring layout differs from the CR52 build");
_Static_assert(sizeof(struct remote_resource_table) == RSC_TABLE_SIZE,
               "resource table size differs from the CR52 build");
_Static_assert(offsetof(struct remote_resource_table, rpmsg_vdev) == 48,
               "rpmsg_vdev offset differs from the CR52 build; check NO_RESOURCE_ENTRIES");
_Static_assert(offsetof(struct remote_resource_table, rpmsg_vring0) == 76,
               "rpmsg_vring0 offset differs from the CR52 build");
_Static_assert(RSC_TABLE_SIZE <= CFG_NOTIFY_FLAG_OFFSET,
               "resource table overlaps the kick flags at slice + 0x500");

#if defined __cplusplus
}
#endif

#endif /* RSC_TABLE_H */
