/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * All rights reserved.
 * Copyright (c) 2015 Xilinx, Inc. All rights reserved.
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * This file populates resource table for BM remote
 * for use by the Linux host
 */

#include <openamp/open_amp.h>
#include "rsc_table.h"
#include "device_memory_map.h"

extern char __resource_table_start;
extern char __resource_table_end;

extern char __resource_table1_start;
extern char __resource_table1_end;

extern char __resource_table2_start;
extern char __resource_table2_end;

#define RPMSG_VDEV_DFEATURES (1 << VIRTIO_RPMSG_F_NS)

/* VirtIO rpmsg device id */
#define VIRTIO_ID_RPMSG_ 7

#define NUM_VRINGS 0x02
#define VRING_ALIGN 0x1000

/* Vring addresses are no longer constants; see rsc_table.h for the layout
 * and init_resource_table() for where `da` is filled in per channel.
 */
#define VRING_SIZE 256

#define NUM_TABLE_ENTRIES 1

/* Added a workaround because FlashWriter/IPL still does not support
 * loading to the SDRAM region. Therefore, the same struct data is
 * duplicated: one copy is located in SDRAM for use by the Linux host
 * (it will be removed when converting to .srec to avoid FlashWriter hang-ups),
 * and the other is placed in VRAM to be manually loaded into SDRAM at runtime.
 */

static struct remote_resource_table __attribute__((section(".resource_table"))) resources = {
    /* Version */
    1,

    /* NUmber of table entries */
    NUM_TABLE_ENTRIES,
    /* reserved fields */
    {
        0,
        0,
    },

    /* Offsets of rsc entries */
    {
        offsetof(struct remote_resource_table, rpmsg_vdev),
    },

    /* Virtio device entry */
    {
        RSC_VDEV,
        VIRTIO_ID_RPMSG_,
        31,
        RPMSG_VDEV_DFEATURES,
        0,
        0,
        0,
        NUM_VRINGS,
        {0, 0},
    },

    /* Vring rsc entry - part of vdev rsc entry.
     * `da` is patched per channel by init_resource_table().  Leaving
     * ADDR_ANY here makes a missing patch fail loudly inside
     * remoteproc_get_io_with_da().
     */
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 1, 0},
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 2, 0},
};

static struct remote_resource_table __attribute__((section(".resource_table1"))) resources1 = {
    /* Version */
    1,

    /* NUmber of table entries */
    NUM_TABLE_ENTRIES,
    /* reserved fields */
    {
        0,
        0,
    },

    /* Offsets of rsc entries */
    {
        offsetof(struct remote_resource_table, rpmsg_vdev),
    },

    /* Virtio device entry */
    {
        RSC_VDEV,
        VIRTIO_ID_RPMSG_,
        31,
        RPMSG_VDEV_DFEATURES,
        0,
        0,
        0,
        NUM_VRINGS,
        {0, 0},
    },

    /* Vring rsc entry - part of vdev rsc entry.
     * `da` is patched per channel by init_resource_table().  Leaving
     * ADDR_ANY here makes a missing patch fail loudly inside
     * remoteproc_get_io_with_da().
     */
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 1, 0},
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 2, 0},
};

static struct remote_resource_table __attribute__((section(".resource_table2"))) resources2 = {
    /* Version */
    1,

    /* NUmber of table entries */
    NUM_TABLE_ENTRIES,
    /* reserved fields */
    {
        0,
        0,
    },

    /* Offsets of rsc entries */
    {
        offsetof(struct remote_resource_table, rpmsg_vdev),
    },

    /* Virtio device entry */
    {
        RSC_VDEV,
        VIRTIO_ID_RPMSG_,
        31,
        RPMSG_VDEV_DFEATURES,
        0,
        0,
        0,
        NUM_VRINGS,
        {0, 0},
    },

    /* Vring rsc entry - part of vdev rsc entry.
     * `da` is patched per channel by init_resource_table().  Leaving
     * ADDR_ANY here makes a missing patch fail loudly inside
     * remoteproc_get_io_with_da().
     */
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 1, 0},
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 2, 0},
};

static const struct remote_resource_table resources_data = {
    /* Version */
    1,

    /* NUmber of table entries */
    NUM_TABLE_ENTRIES,
    /* reserved fields */
    {
        0,
        0,
    },

    /* Offsets of rsc entries */
    {
        offsetof(struct remote_resource_table, rpmsg_vdev),
    },

    /* Virtio device entry */
    {
        RSC_VDEV,
        VIRTIO_ID_RPMSG_,
        31,
        RPMSG_VDEV_DFEATURES,
        0,
        0,
        0,
        NUM_VRINGS,
        {0, 0},
    },

    /* Vring rsc entry - part of vdev rsc entry.
     * `da` is patched per channel by init_resource_table().  Leaving
     * ADDR_ANY here makes a missing patch fail loudly inside
     * remoteproc_get_io_with_da().
     */
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 1, 0},
    {FW_RSC_U32_ADDR_ANY, VRING_ALIGN, VRING_SIZE, 2, 0},
};

/**
  * @brief  Materialise one channel's resource table in shared RAM.
  * @param  rsc_index  channel index
  * @note   The .resource_table* sections are stripped from .bin/.srec (see
  *         top-level CMakeLists.txt), so nothing is loaded at the slice base
  *         and this copy is what actually creates the table.
  * @note   Vring `da` is derived from the slice base so each channel drives
  *         its own vrings.
  */
void init_resource_table(uint8_t rsc_index)
{
    struct remote_resource_table *p_table;
    int                           len = 0;

    p_table = (struct remote_resource_table *)get_resource_table(rsc_index, &len);

    if ((p_table == NULL) || (len < (int)sizeof(resources_data)))
    {
        return;
    }

    (void)memcpy(p_table, &resources_data, sizeof(resources_data));

    /* Slice base == resource-table address, placed by lscript_common.ld */
    p_table->rpmsg_vring0.da = (uint32_t)((uintptr_t)p_table + VRING_TX_OFFSET);
    p_table->rpmsg_vring1.da = (uint32_t)((uintptr_t)p_table + VRING_RX_OFFSET);
}

/**
  * @brief  Return shared-RAM address and size of a channel's resource table.
  * @param  rsc_index  channel index
  * @param  p_len     [out] table size [byte]; set to 0 on failure
  * @retval Table base address, or NULL when no slice is reserved for rsc_index
  */
void *get_resource_table(uint8_t rsc_index, int *p_len)
{
    void *p_table = NULL;
    int   len     = 0;

    switch (rsc_index)
    {
        case 0U:
            p_table = (void *)&__resource_table_start;
            len     = (int)(&__resource_table_end - &__resource_table_start);
            break;

        case 1U:
            p_table = (void *)&__resource_table1_start;
            len     = (int)(&__resource_table1_end - &__resource_table1_start);
            break;

        case 2U:
            p_table = (void *)&__resource_table2_start;
            len     = (int)(&__resource_table2_end - &__resource_table2_start);
            break;

        default:
            /* No slice reserved for this channel. */
            break;
    }

    if (p_len != NULL)
    {
        *p_len = len;
    }

    return p_table;
}
