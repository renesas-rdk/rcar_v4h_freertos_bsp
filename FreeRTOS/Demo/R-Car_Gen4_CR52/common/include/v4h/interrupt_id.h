/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

/**
 * @defgroup Interrupt_ID_V4H
 * @brief Interrupt ID list for the V4H platform.
 * @ingroup Interrupt_ID
 * @{
 */

#ifndef INTERRUPT_ID_H
#define INTERRUPT_ID_H

#ifdef __cplusplus
extern "C" {
#endif

#define __FPU_PRESENT             1

/***********************************************************************************************************************
 * Includes
 **********************************************************************************************************************/
#include <stdint.h>

/***********************************************************************************************************************
 * Macro definitions
 **********************************************************************************************************************/
/**
 * @brief Reserved priority bit
 */
#define RESERVED_PRIORITY_BIT 3

/**
 * @brief Max priority value
 */
#define MAX_PRIORITY_VALUE 31

/**
 * @brief Macro to check if the priority exceeds the maximum value
 */
#define IPRIORITY(x) (((x <= MAX_PRIORITY_VALUE && x >= 0) ? x : MAX_PRIORITY_VALUE) << RESERVED_PRIORITY_BIT)

 /**
 * @brief ARM Generic Physical Timer Interrupt number
 */
#define R_OS_BSP_GENERIC_ARM_TIMER_IRQNUM 0x001E

/**
 * @brief HSCIF Interrupt number
 */
#define SCIF0_INT_ID    0x011B
#define SCIF1_INT_ID    0x011C
#define SCIF3_INT_ID    0x011D
#define SCIF4_INT_ID    0x011E
#define HSCIF0_INT_ID   0x0116
#define HSCIF1_INT_ID   0x0117
#define HSCIF2_INT_ID   0x0118
#define HSCIF3_INT_ID   0x0119

/**
 * @brief SCP2CR
 */
#define SCP2CR_INT_BASE_ID 0x00D6

/**
 * @brief Interrupt IDs of GPIO group
 */
#define INTID_GPIO_GRP0                  0x028B
#define INTID_GPIO_GRP1                  0x028F
#define INTID_GPIO_GRP2                  0x0293
#define INTID_GPIO_GRP3                  0x0297
#define INTID_GPIO_GRP4                  0x029B
#define INTID_GPIO_GRP5                  0x029F
#define INTID_GPIO_GRP6                  0x02A3
#define INTID_GPIO_GRP7                  0x02A7
#define INTID_GPIO_GRP8                  0x02AB
#define INTID_GPIO_NO_EXIST              0x0000

/**
 * @brief Interrupt IDs of I2C driver
 */
#define INTID_I2C_IF0                    0x0282
#define INTID_I2C_IF1                    0x0283
#define INTID_I2C_IF2                    0x0284
#define INTID_I2C_IF3                    0x0285
#define INTID_I2C_IF4                    0x0286
#define INTID_I2C_IF5                    0x0287
#define INTID_I2C_NO_EXIST               0x0000

/**
 * @brief Interrupt IDs of SPI driver
 */
#define INTID_MSIOF_CH0                  0x010F
#define INTID_MSIOF_CH1                  0x0110
#define INTID_MSIOF_CH2                  0x0111
#define INTID_MSIOF_CH3                  0x0112
#define INTID_MSIOF_CH4                  0x0113
#define INTID_MSIOF_CH5                  0x0114
#define INTID_MSIOF_NO_EXIST             0x0000

/**
 * @brief Interrupt IDs of CAN-FD driver (GIC SPI 412/413 + 32)
 *        CH: TX complete / channel error of all channels, GLOBAL: RX FIFO / global error.
 */
#define INTID_CANFD_CH                   0x01BC
#define INTID_CANFD_GLOBAL               0x01BD

/**
 * @brief Interrupt IDs of SYS-DMAC group 0
 */
#define INTID_SYSDMA0_CH0                0x0072
#define INTID_SYSDMA0_CH1                0x0073
#define INTID_SYSDMA0_CH2                0x0074
#define INTID_SYSDMA0_CH3                0x0075
#define INTID_SYSDMA0_CH4                0x0076
#define INTID_SYSDMA0_CH5                0x0077
#define INTID_SYSDMA0_CH6                0x0078
#define INTID_SYSDMA0_CH7                0x0079
#define INTID_SYSDMA0_CH8                0x007A
#define INTID_SYSDMA0_CH9                0x007B
#define INTID_SYSDMA0_CH10               0x007C
#define INTID_SYSDMA0_CH11               0x007D
#define INTID_SYSDMA0_CH12               0x007E
#define INTID_SYSDMA0_CH13               0x007F
#define INTID_SYSDMA0_CH14               0x0080
#define INTID_SYSDMA0_CH15               0x0081
#define INTID_SYSDMA0_NO_EXIST           0x0000

/**
 * @brief Interrupt IDs of SYS-DMAC group 1
 */
#define INTID_SYSDMA1_CH0                0x0084
#define INTID_SYSDMA1_CH1                0x0085
#define INTID_SYSDMA1_CH2                0x0086
#define INTID_SYSDMA1_CH3                0x0087
#define INTID_SYSDMA1_CH4                0x0088
#define INTID_SYSDMA1_CH5                0x0089
#define INTID_SYSDMA1_CH6                0x008A
#define INTID_SYSDMA1_CH7                0x008B
#define INTID_SYSDMA1_CH8                0x008C
#define INTID_SYSDMA1_CH9                0x008D
#define INTID_SYSDMA1_CH10               0x008E
#define INTID_SYSDMA1_CH11               0x008F
#define INTID_SYSDMA1_CH12               0x0090
#define INTID_SYSDMA1_CH13               0x0091
#define INTID_SYSDMA1_CH14               0x0092
#define INTID_SYSDMA1_CH15               0x0093
#define INTID_SYSDMA1_NO_EXIST           0x0000

/**
 * @brief Interrupt IDs of RT-DMAC group 0
 */
#define INTID_RTDMA0_CH0                0x002A
#define INTID_RTDMA0_CH1                0x002B
#define INTID_RTDMA0_CH2                0x002C
#define INTID_RTDMA0_CH3                0x002D
#define INTID_RTDMA0_CH4                0x002E
#define INTID_RTDMA0_CH5                0x002F
#define INTID_RTDMA0_CH6                0x0030
#define INTID_RTDMA0_CH7                0x0031
#define INTID_RTDMA0_CH8                0x0032
#define INTID_RTDMA0_CH9                0x0033
#define INTID_RTDMA0_CH10               0x0034
#define INTID_RTDMA0_CH11               0x0035
#define INTID_RTDMA0_CH12               0x0036
#define INTID_RTDMA0_CH13               0x0037
#define INTID_RTDMA0_CH14               0x0038
#define INTID_RTDMA0_CH15               0x0039
#define INTID_RTDMA0_NO_EXIST           0x0000

/**
 * @brief Interrupt IDs of RT-DMAC group 1
 */
#define INTID_RTDMA1_CH0                0x003C
#define INTID_RTDMA1_CH1                0x003D
#define INTID_RTDMA1_CH2                0x003E
#define INTID_RTDMA1_CH3                0x003F
#define INTID_RTDMA1_CH4                0x0040
#define INTID_RTDMA1_CH5                0x0041
#define INTID_RTDMA1_CH6                0x0042
#define INTID_RTDMA1_CH7                0x0043
#define INTID_RTDMA1_CH8                0x0044
#define INTID_RTDMA1_CH9                0x0045
#define INTID_RTDMA1_CH10               0x0046
#define INTID_RTDMA1_CH11               0x0047
#define INTID_RTDMA1_CH12               0x0048
#define INTID_RTDMA1_CH13               0x0049
#define INTID_RTDMA1_CH14               0x004A
#define INTID_RTDMA1_CH15               0x004B
#define INTID_RTDMA1_NO_EXIST           0x000

/**
 * @brief Interrupt IDs of RT-DMAC group 2
 */
#define INTID_RTDMA2_CH0                0x004E
#define INTID_RTDMA2_CH1                0x004F
#define INTID_RTDMA2_CH2                0x0050
#define INTID_RTDMA2_CH3                0x0051
#define INTID_RTDMA2_CH4                0x0052
#define INTID_RTDMA2_CH5                0x0053
#define INTID_RTDMA2_CH6                0x0054
#define INTID_RTDMA2_CH7                0x0055
#define INTID_RTDMA2_CH8                0x0056
#define INTID_RTDMA2_CH9                0x0057
#define INTID_RTDMA2_CH10               0x0058
#define INTID_RTDMA2_CH11               0x0059
#define INTID_RTDMA2_CH12               0x005A
#define INTID_RTDMA2_CH13               0x005B
#define INTID_RTDMA2_CH14               0x005C
#define INTID_RTDMA2_CH15               0x005D
#define INTID_RTDMA2_NO_EXIST           0x0000

/**
 * @brief Interrupt IDs of RT-DMAC group 3
 */
#define INTID_RTDMA3_CH0                0x0060
#define INTID_RTDMA3_CH1                0x0061
#define INTID_RTDMA3_CH2                0x0062
#define INTID_RTDMA3_CH3                0x0063
#define INTID_RTDMA3_CH4                0x0064
#define INTID_RTDMA3_CH5                0x0065
#define INTID_RTDMA3_CH6                0x0066
#define INTID_RTDMA3_CH7                0x0067
#define INTID_RTDMA3_CH8                0x0068
#define INTID_RTDMA3_CH9                0x0069
#define INTID_RTDMA3_CH10               0x006A
#define INTID_RTDMA3_CH11               0x006B
#define INTID_RTDMA3_CH12               0x006C
#define INTID_RTDMA3_CH13               0x006D
#define INTID_RTDMA3_CH14               0x006E
#define INTID_RTDMA3_CH15               0x006F
#define INTID_RTDMA3_NO_EXIST           0x0000

#ifdef __cplusplus
}
#endif

/** @} */ // end of Interrupt_ID

#endif /* INTERRUPT_ID_H*/
