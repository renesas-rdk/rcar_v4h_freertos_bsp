/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * Pure-C helpers shared by the CR52 MAC driver and the host unit check (no target headers).
 *
 * kc_rx_accept: RX acceptance rule. A frame is kept when it holds an Ethernet header and has EtherType
 *   0x88A4 (EtherCAT). Destination MAC (unicast or ff:ff:ff:ff:ff:ff) and source MAC (including the board's
 *   own MAC) are NOT used. A simulator on a direct cable returns the master frame unchanged, so it arrives
 *   with dst = broadcast and src = board MAC (the driver overwrites the source of every frame it sends).
 *
 * kc_link_resolve: speed/duplex from the PHY registers, same resolution order as Linux genphy_read_status
 *   (drivers/net/phy/phy_device.c): 1000BASE-T status masked with the local 1000BASE-T control (<< 2),
 *   then the autonegotiation advertisement ANDed with the link partner ability, else forced bits of BMCR.
 *   Register numbers and bits are those of IEEE 802.3 clause 22 as in Linux include/uapi/linux/mii.h:
 *   BMCR 0 (ANENABLE 0x1000, SPEED100 0x2000, SPEED1000 0x0040, FULLDPLX 0x0100), BMSR 1 (LSTATUS 0x0004,
 *   ANEGCOMPLETE 0x0020), ADVERTISE 4, LPA 5 (10HALF 0x0020, 10FULL 0x0040, 100HALF 0x0080, 100FULL 0x0100),
 *   CTRL1000 9, STAT1000 10 (LPA_1000HALF 0x0400, LPA_1000FULL 0x0800).
 */
#ifndef CR52_LINK_H
#define CR52_LINK_H
#include <stdint.h>

static inline int kc_rx_accept(const uint8_t *f, int n, const uint8_t board_mac[6])
{
    (void)board_mac;   /* deliberately unused: no source-MAC based drop */
    return (n >= 14) && (f[12] == 0x88U) && (f[13] == 0xA4U);
}

/* returns 0 = resolved, -1 = no link, -2 = autonegotiation not complete */
static inline int kc_link_resolve(uint32_t bmcr, uint32_t bmsr, uint32_t adv, uint32_t lpa,
                                  uint32_t ctrl1000, uint32_t stat1000, uint32_t *speed, uint32_t *full)
{
    if ((bmsr & 0x0004U) == 0U) { return -1; }
    if ((bmcr & 0x1000U) != 0U)
    {
        uint32_t lpagb = stat1000 & (ctrl1000 << 2), l = lpa & adv;
        if ((bmsr & 0x0020U) == 0U) { return -2; }
        if ((lpagb & 0x0800U) != 0U)      { *speed = 1000U; *full = 1U; }
        else if ((lpagb & 0x0400U) != 0U) { *speed = 1000U; *full = 0U; }
        else if ((l & 0x0100U) != 0U)     { *speed = 100U;  *full = 1U; }
        else if ((l & 0x0080U) != 0U)     { *speed = 100U;  *full = 0U; }
        else if ((l & 0x0040U) != 0U)     { *speed = 10U;   *full = 1U; }
        else                              { *speed = 10U;   *full = 0U; }
    }
    else
    {
        *speed = ((bmcr & 0x0040U) != 0U) ? 1000U : (((bmcr & 0x2000U) != 0U) ? 100U : 10U);
        *full = ((bmcr & 0x0100U) != 0U) ? 1U : 0U;
    }
    return 0;
}
#endif
