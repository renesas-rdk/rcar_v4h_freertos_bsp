/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * AVB0 (ravb) register and descriptor definitions: TX and RX in ONE DBAT table.
 * Offsets/values cited to Linux v6.18 drivers/net/ethernet/renesas/ravb.h:
 *   CCC=0x0000 DBAT=0x0004 CSR=0x000C RCR=0x0090 RQC0=0x0094 TGC=0x0300 TCCR=0x0304
 *   RIC0=0x0360 RIS0=0x0364 RIC1=0x0368 RIC2=0x0370 ECMR=0x0500 RFLR=0x0508 ECSR=0x0510
 *   PSR=0x0528 GECMR=0x05B0 MAHR=0x05C0 MALR=0x05C8 CSR0=0x0800
 * Values: CCC_OPC_* ravb.h:220-223, CSR_OPS ravb.h:235-237, ECMR_TE=0x20 RE=0x40 DM=0x2 ZPF=0x80000,
 *   TCCR_TSRQ0=0x1 TCCR_TFEN=0x100 TGC_TQP_AVBMODE1=0x10, DT_* ravb.h:893-909.
 * Memory map (CR52 DRAM 0x40100000-0x40AFFFFF; image end 0x402C9010; SHM 0x96600000-0x969FFFFF excluded):
 *   DBAT table  0x40A00000  22 x 8 B (0x40A00000-0x40A000AF); entry 0 = TX BE queue, entry 4 = RX queue
 *   TX ring     0x40A00100  2 x 8 B  (entry0 DT_FSINGLE ds=60 dptr=FRAME; entry1 DT_LINKFIX -> TX ring)
 *   TX frame    0x40A00200  60 B
 *   RX ring     0x40A00400  8 x 20 B + LINKFIX entry at +160 (0x40A004A0..0x40A004B3)
 *   RX buffers  0x40A00800 + i*0x800, i = 0..7 (end exclusive 0x40A04800)
 * No overlap: DBAT(0x40A00000-0x40A000AF) < TX ring(0x40A00100) < frame(0x40A00200..0x40A0023B)
 *   < RX ring(0x40A00400) < RX buffers(0x40A00800..0x40A047FF).
 */
#ifndef AVB0_REGS_H
#define AVB0_REGS_H

#include <stdint.h>
#include "device_cfg.h"     /* AVB0_BASE_ADDR (device specific) */

#define RAVB_CCC            0x0000UL
#define RAVB_DBAT           0x0004UL
#define RAVB_CSR            0x000CUL
#define RAVB_RCR            0x0090UL
#define RAVB_RQC0           0x0094UL
#define RAVB_TGC            0x0300UL
#define RAVB_TCCR           0x0304UL
#define RAVB_RIC0           0x0360UL
#define RAVB_RIS0           0x0364UL
#define RAVB_RIC1           0x0368UL
#define RAVB_RIC2           0x0370UL
#define RAVB_ECMR           0x0500UL
#define RAVB_RFLR           0x0508UL
#define RAVB_ECSR           0x0510UL
#define RAVB_PSR            0x0528UL
#define RAVB_GECMR          0x05B0UL
#define RAVB_MAHR           0x05C0UL
#define RAVB_MALR           0x05C8UL
#define RAVB_CSR0           0x0800UL

#define RAVB_REG32(off)     (*(volatile uint32_t *)(AVB0_BASE_ADDR + (off)))

#define CCC_OPC_MASK        0x00000003UL
#define CCC_OPC_CONFIG      0x00000001UL
#define CCC_OPC_OPERATION   0x00000002UL
#define CSR_OPS_MASK        0x0000000FUL
#define CSR_OPS_CONFIG      0x00000002UL
#define ECMR_TE             0x00000020UL
#define ECMR_RE             0x00000040UL
#define ECMR_DM             0x00000002UL
#define ECMR_ZPF            0x00080000UL
#define GECMR_SPEED_100     0x00000000UL
#define GECMR_SPEED_1000    0x00000001UL
#define TCCR_TSRQ0          0x00000001UL
#define TCCR_TFEN           0x00000100UL
#define TGC_TQP_AVBMODE1    0x00000010UL
#define RFLR_VALUE_RCAR     0x00000804UL
#define RCR_VALUE_RCAR      0x1800001FUL
#define RIC0_FRE0           0x00000001UL
#define RIC0_FRE1           0x00000002UL
#define RIC2_QFE0           0x00000001UL
#define RIC2_QFE1           0x00000002UL
#define RIC2_RFFE           0x80000000UL
#define RIC0_VALUE_RCAR     (RIC0_FRE0 | RIC0_FRE1)
#define RIC2_VALUE_RCAR     (RIC2_QFE0 | RIC2_QFE1 | RIC2_RFFE)

#define DT_FSINGLE          0x70U
#define DT_LINKFIX          0x90U
#define DT_EOS              0xA0U
#define DT_FEMPTY           0xC0U
#define DT_EEMPTY           0x30U

#define DBAT_ENTRY_NUM      22U
#define DESC_SIZE           8U
#define TX_QUEUE_OFFSET     0U
#define RX_QUEUE_OFFSET     4U
#define RX_DESC_STRIDE      20U
#define RX_NUM_RING         8U
#define RX_BUF_BYTES        2048U

#define RING_BASE           0x40A00000UL
#define TX_RING_BASE        0x40A00100UL
#define FRAME_BASE          0x40A00200UL
#define FRAME_BYTES         60U
#define RX_RING_BASE        0x40A00400UL
#define RX_BUF_BASE         0x40A00800UL
#define RX_BUF_ADDR(n)      (RX_BUF_BASE + (uint32_t)(n) * RX_BUF_BYTES)
#define RX_BUF_END          (RX_BUF_ADDR(RX_NUM_RING - 1U) + RX_BUF_BYTES)
#define DRAM_LO             0x40100000UL
#define DRAM_HI_EXCL        0x40B00000UL
#define SHM_BASE            0x96600000UL
#define SHM_SIZE            0x00400000UL

#endif /* AVB0_REGS_H */
