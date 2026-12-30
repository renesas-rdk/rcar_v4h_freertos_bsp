/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include <metal/io.h>
#include <openamp/remoteproc.h>
#include "platform_rcar.h"
#include "FreeRTOS.h"

/* prototype */
void rcar_proc_interrupt_cb(void *arg);
void *metal_machine_io_mem_map(void *va, metal_phys_addr_t pa,
			       size_t size, unsigned int flags);

void rcar_proc_interrupt_cb(void *arg)
{
    /* TODO: Support OpenAMP/RPmsg interrupt mode */
    (void)arg;
	return;
}

/* Implementation of io mem mapping function */
void *metal_machine_io_mem_map(void *va, metal_phys_addr_t pa,
			       size_t size, unsigned int flags)
{
	metal_unused(size);
	metal_unused(flags);

	/* Add implementation here */
    /* Since virtual address is not used, just return the physical address */
    va = (void *)pa;

	return va;
}

/* Implementation of remoteproc device for RCar */

/* Initialize the remoteproc instance
- Create a metal device
- Get IO regison accessor: metal_device_io_region
- Register interrupt handler, enable interrupt 
 -> Change to an MFIS instance
*/
static struct remoteproc *
rcar_proc_init(struct remoteproc *rproc,
              const struct remoteproc_ops *ops,
              void *arg)
{
    (void)ops;
    struct remoteproc_priv *rproc_priv = arg;
    struct remoteproc *ret = NULL;
    struct mfis_channel *mfis;
    int mfis_ret;

    if ((rproc != NULL) && (arg != NULL))
    {
        /* MISRA-C:2012 Rule 11.5 deviation
         * arg is expected to point to struct mfis_channel by design.
         */
        mfis = rproc_priv->p_mfis_ch;
        if (rproc_priv->use_mfis != 0U)
        {
            mfis->cb_function = rcar_proc_interrupt_cb;
            mfis->arg = mfis;
            R_VIRTIO_DebugTrace("remoteproc: MFIS init begin");
            mfis_ret = mfis_init(mfis);
            if (mfis_ret == 0)
            {
                R_VIRTIO_DebugTrace("remoteproc: MFIS init complete");
                ret = rproc;
            }
            else
            {
                R_VIRTIO_DebugTrace("remoteproc: MFIS init failed");
            }
        }
        else
        {
            R_VIRTIO_DebugTrace("remoteproc: skip MFIS; polling mode");
            ret = rproc;
        }
    }

    return ret;
}


/* Remove the remoteproc instance
- Disable, unregister interrupt
- Close metal device
*/
static void rcar_proc_remove(struct remoteproc *rproc)
{
    struct remoteproc_priv *priv = (struct remoteproc_priv *)rproc->priv;

    if ((priv != NULL) && (priv->use_mfis != 0U))
    {
        mfis_deinit(priv->p_mfis_ch);
    }
}

/* Memory map the memory with physical address or destination address as input
- Create and initialize `struct remoteproc_mem` object to contain shared mem info
- Create and initialize `struct metal_io_region` object to assign to rproc device
- Add the `metal_io_region` to rproc device
*/
static void *
rcar_proc_mmap(struct remoteproc *rproc, metal_phys_addr_t *pa,
              metal_phys_addr_t *da, size_t size,
              unsigned int attribute, struct metal_io_region **io)
{
    struct remoteproc_mem *mem = NULL;
    struct metal_io_region *tmpio = NULL;
    metal_phys_addr_t lpa;
    metal_phys_addr_t lda;
    void *ret = NULL;

    R_VIRTIO_DebugTrace("remoteproc: mmap callback enter");

    /*
     * OpenAMP permits either address pointer to be NULL.  The platform
     * callers map a physical address with da == NULL, so dereferencing da
     * here raises a data abort on CR52 during R_VIRTIO_BE_Create().
     */
    lpa = (pa != NULL) ? *pa : METAL_BAD_PHYS;
    lda = (da != NULL) ? *da : METAL_BAD_PHYS;

    if ((lpa != METAL_BAD_PHYS) || (lda != METAL_BAD_PHYS))
    {
        if (lpa == METAL_BAD_PHYS)
        {
            lpa = lda;
        }
        
        if (lda == METAL_BAD_PHYS)
        {
            lda = lpa;
        }

        if (attribute == 0U)
        {
            attribute = ATTR_NORM_SHARED_NCACHE_PRIV_RW_USER_RW;
        }

        mem = metal_allocate_memory(sizeof(*mem));
        if (mem != NULL)
        {
            mem->pa = lpa;

            tmpio = metal_allocate_memory(sizeof(*tmpio));
            if (tmpio != NULL)
            {
                /* MISRA-C:2012 Rule 11.x deviation
                 * Casting physical address to pointer is platform specific.
                 * On this platform, VA == PA mapping is guaranteed by design.
                 */
                metal_io_init(tmpio,
                              (void *)lpa,
                              &mem->pa,
                              size,
                              (sizeof(metal_phys_addr_t) << 3),
                              attribute,
                              NULL);

                /* Init the memory object and assign to rproc */
                remoteproc_init_mem(mem, NULL, lpa, lda, size, tmpio);
                remoteproc_add_mem(rproc, mem);

                if (io != NULL)
                {
                    *io = tmpio;
                }

                if (pa != NULL)
                {
                    *pa = lpa;
                }

                if (da != NULL)
                {
                    *da = lda;
                }

                ret = metal_io_phys_to_virt(tmpio, mem->pa);
            }
            else
            {
                metal_free_memory(mem);
            }
        }
    }

    R_VIRTIO_DebugTrace((ret != NULL) ?
                        "remoteproc: mmap callback success" :
                        "remoteproc: mmap callback failed");
    return ret;
}


/* Notify the remote
- Trigger interrupt to remote
*/
static int rcar_proc_notify(struct remoteproc *rproc, uint32_t id)
{
    struct remoteproc_priv *priv = rproc->priv;
    uint16_t irq_id = (uint16_t)id;
    irq_id &= (uint16_t)0x7FFF;

    if (priv->use_mfis != 0U)
    {
        return mfis_trigger_interrupt(priv->p_mfis_ch, irq_id);
    }

    if (priv->notify_rx_addr != 0U)
    {
        *(volatile uint32_t *)priv->notify_rx_addr =
            ((uint32_t)irq_id << 1U) | 1U;
        return 0;
    }

    return -1;
}

/* Remote processor operations from Arm Cortex R to Cortex A. It defines
 * notification operation and remote processor management operations.
 */
const struct remoteproc_ops rcar_r_a_proc_ops = {
    .init   = &rcar_proc_init,
    .remove = &rcar_proc_remove,
    .mmap   = &rcar_proc_mmap,
    .notify = &rcar_proc_notify,
    // Do not implement since CR can boot independently
    .start  = NULL,
    .stop   = NULL,
    .shutdown = NULL,
};
