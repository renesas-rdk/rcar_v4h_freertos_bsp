/*************************************************************************************************************
* Copyright (c) 2026 Renesas Electronics Corporation
*
* SPDX-License-Identifier: MIT
 *************************************************************************************************************/

#ifndef DEVICE_MEMORY_MAP_H
#define DEVICE_MEMORY_MAP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "rcar_utils.h"

typedef enum e_mem_attr {
    DEVICE_ATTR,
    RAM_ATTR,
    RAM_NOCACHE_ATTR,
    RAM_TEXT_ATTR,
    RAM_RO_ATTR,
    SRAM_ATTR,
    FLASH_ATTR,
    TCM_ATTR
} e_mem_attr_t;

typedef struct st_memory_region {
    e_memory_type_t type;
    st_memory_t mem_addr;
    e_mem_attr_t attr;
} st_memory_region_t;

/******************************************************************************
 *                           Share memory Configuration                       *
 ******************************************************************************/
/*
 * OpenAMP window shared with the RCar Linux reference client.  Channel 0's
 * resource table (0x96600000) gets its own IO region, so the general VirtIO
 * window starts at the following page to avoid overlapping IO regions.
 * That gap also keeps the table unreachable through the data-plane region.
 *
 * Per-channel addresses are deliberately NOT constants here: they are
 * derived from the channel's slice base.  See rsc_table.h for the layout.
 */
#define SHARED_CH_RAM_BASE        (0x96601000UL)
#define SHARED_CH_RAM_SIZE        (0x003FF000UL)       /* -> 0x96A00000   */
#define NOTIFY_FLAG_OFFSET        (0x500UL)

/*
 * Shared-memory contract used by the RCar Linux reference client.
 *
 * Each channel owns one CH_SLICE_SIZE-aligned slice of the CR<->CA
 * shared window. The slice base IS the channel's resource-table address,
 * placed by common/linker/lscript_common.ld:
 *
 *   ch0 : 0x96600000    ch1 : 0x96700000    ch2 : 0x96800000
 *
 * Everything else is derived from the slice base:
 *
 *   + 0x00000  resource table                  (e.g. 0x96600000 for ch0)
 *   + 0x00500  kick flags, NOTIFY_FLAG_OFFSET  (e.g. 0x96600500 for ch0)
 *   + 0x10000  vring 0, CR52 -> Linux          (e.g. 0x96610000 for ch0)
 *   + 0x20000  vring 1, Linux -> CR52          (e.g. 0x96620000 for ch0)
 *   + 0x30000  RPMsg buffer pool, 0x40000      (e.g. 0x96630000 - 0x96670000 for ch0)
 *
 * Never bake absolute addresses into the resource-table template: all
 * channels are initialised from the same template, so a hardcoded vring
 * `da` makes every channel alias channel 0's data plane.
 */
#define CH_SLICE_SIZE             (0x00100000UL) /* [byte] per channel; enforced by linker script */
#define VRING_TX_OFFSET           (0x00010000UL) /* [byte] from slice base */
#define VRING_RX_OFFSET           (0x00020000UL) /* [byte] from slice base */
#define RPMSG_BUF_OFFSET          (0x00030000UL) /* [byte] from slice base */
#define RPMSG_BUF_SIZE            (0x00040000UL) /* [byte] 2 x VRING_SIZE x 512 */

/* =============== V4H 32-bit address map (Address Map r1p30) =============== */

/* --- Optional external memory windows (enable only when used) --- */
#define RPC_FLASH_ADDRESS         0x08000000U          /* RPC memory space                  */
#define RPC_FLASH_SIZE            0x04000000U          /* -> 0x0BFFFFFF                     */
#define PCIE0_MEM_ADDRESS         0x30000000U          /* PCIe0 memory                      */
#define PCIE0_MEM_SIZE            0x10000000U          /* -> 0x3FFFFFFF                     */
#define PCIE1_MEM_ADDRESS         0xC0000000U          /* PCIe1 memory                      */
#define PCIE1_MEM_SIZE            0x10000000U          /* -> 0xCFFFFFFF                     */

/* --- DDR0 shadow A: only CR52-owned windows --- */
#define OSAL_MEMORY_ADDRESS       0x6B800000U
#define OSAL_MEMORY_SIZE          0x1D600000U          /* -> 0x88DFFFFF                     */
#define LDR_MEMORY_ADDRESS        0x8E200000U
#define LDR_MEMORY_SIZE           0x00100000U          /* -> 0x8E2FFFFF                     */
#define SHARE_CR_CA_ADDRESS       0x8E600000U
#define SHARE_CR_CA_SIZE          0x10000000U          /* -> 0x9E5FFFFF                     */
#define LINUX_CMA_ADDRESS_0       0xA2600000U
#define LINUX_CMA_SIZE_0          0x1DA00000U          /* -> 0xBFFFFFFF                     */

/* --- On-chip SRAM --- */
#define RT_VRAM_ADDRESS           0xE0000000U          /* RT-VRAM0/1                        */
#define RT_VRAM_SIZE              0x04000000U          /* -> 0xE3FFFFFF                     */

/* --- 0xE6000000..0xFFFFFFFF split: registers vs memory --- */
#define PERIPH_P0_ADDRESS         0xE6000000U          /* TOP/RT regs                       */
#define PERIPH_P0_SIZE            0x00300000U          /* -> 0xE62FFFFF                     */
#define SYSTEM_RAM_ADDRESS        0xE6300000U          /* System RAM 1MB                    */
#define SYSTEM_RAM_SIZE           0x00100000U          /* -> 0xE63FFFFF                     */
#define PERIPH_P1_ADDRESS         0xE6400000U          /* HSC/PER0/MM/VIO/RT regs           */
#define PERIPH_P1_SIZE            0x04D00000U          /* -> 0xEB0FFFFF                     */
#define BOOT_MEM_ADDRESS          0xEB100000U          /* BootROM + BKBUF + RT-VRAM0 mirror */
#define BOOT_MEM_SIZE             0x00200000U          /* -> 0xEB2FFFFF                     */
#define PERIPH_P2_ADDRESS         0xEB300000U          /* SSI..GIC..RT-DMAC..WCRC           */
#define PERIPH_P2_SIZE            0x14D00000U          /* -> 0xFFFFFFFF                     */

static const st_memory_region_t RCAR_MEMMORY_ARR[] = {
    /* DDR windows */
    {.type = OSAL,       .mem_addr = {OSAL_MEMORY_ADDRESS,   OSAL_MEMORY_SIZE}, .attr = RAM_ATTR        },
    {.type = SHARE_MEM,  .mem_addr = {LDR_MEMORY_ADDRESS,    LDR_MEMORY_SIZE }, .attr = RAM_NOCACHE_ATTR},
    {.type = SHARE_MEM,  .mem_addr = {SHARE_CR_CA_ADDRESS,   SHARE_CR_CA_SIZE}, .attr = RAM_NOCACHE_ATTR},
    {.type = SHARE_MEM,  .mem_addr = {LINUX_CMA_ADDRESS_0,   LINUX_CMA_SIZE_0}, .attr = RAM_NOCACHE_ATTR},

    /* On-chip SRAM */
    {.type = SHARE_MEM,  .mem_addr = {RT_VRAM_ADDRESS,       RT_VRAM_SIZE    }, .attr = RAM_NOCACHE_ATTR},

    /* 0xE6000000..0xFFFFFFFF */
    {.type = PERIPHERAL, .mem_addr = {PERIPH_P0_ADDRESS,     PERIPH_P0_SIZE  }, .attr = DEVICE_ATTR     },
    {.type = SHARE_MEM,  .mem_addr = {SYSTEM_RAM_ADDRESS,    SYSTEM_RAM_SIZE }, .attr = RAM_NOCACHE_ATTR},
    {.type = PERIPHERAL, .mem_addr = {PERIPH_P1_ADDRESS,     PERIPH_P1_SIZE  }, .attr = DEVICE_ATTR     },
    {.type = SHARE_MEM,  .mem_addr = {BOOT_MEM_ADDRESS,      BOOT_MEM_SIZE   }, .attr = RAM_NOCACHE_ATTR},
    {.type = PERIPHERAL, .mem_addr = {PERIPH_P2_ADDRESS,     PERIPH_P2_SIZE  }, .attr = DEVICE_ATTR     },

    #if defined(BSP_USE_RPC_FLASH)
    {.type = PERIPHERAL, .mem_addr = {RPC_FLASH_ADDRESS,     RPC_FLASH_SIZE  }, .attr = RAM_RO_ATTR     },
    #endif
    #if defined(BSP_USE_PCIE0)
    {.type = PERIPHERAL, .mem_addr = {PCIE0_MEM_ADDRESS,     PCIE0_MEM_SIZE  }, .attr = DEVICE_ATTR     },
    #endif
    #if defined(BSP_USE_PCIE1)
    {.type = PERIPHERAL, .mem_addr = {PCIE1_MEM_ADDRESS,     PCIE1_MEM_SIZE  }, .attr = DEVICE_ATTR     },
    #endif
};

#ifdef __cplusplus
}
#endif

#endif // DEVICE_MEMORY_MAP_H
