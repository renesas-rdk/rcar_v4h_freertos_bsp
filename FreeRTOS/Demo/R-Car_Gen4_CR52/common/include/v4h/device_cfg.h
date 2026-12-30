/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

/**
 * @defgroup DEVICE_CFG
 * @{
 * @brief Macros definition for R-Car V4H
 *
 */

#ifndef DEVICE_CFG_H
#define DEVICE_CFG_H

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************
 *                     ARM Generic Counter Configuration                      *
 ******************************************************************************/
/* ARM Generic Counter Based Address on R-Car Gen4 (V4H) devices */
#define GENERIC_COUNTER_BASE_ADD         0xE6080000UL

/* ARM Generic Counter Control Register Offset on R-Car Gen4 (V4H) devices */
#define GENERIC_COUNTER_CNTCR_OFFSET     0UL

/* ARM Generic Timer Frequency on R-Car Gen4 (V4H) devices */
#define GENERIC_TIMER_CLK                16666667UL

#ifndef __ASSEMBLER__
#include "stdint.h"
#include "device_tree.h"
#include "interrupt_id.h"

/******************************************************************************
 *                            GIC Configuration                               *
 ******************************************************************************/
#define CR52_GICD_ADDR                   ((void *)0xF0000000U)
#define CR52_GICR_ADDR                   ((void *)0xF0100000U)

/******************************************************************************
 *          Clock Pulse Generator and Software Reset Configuration            *
 ******************************************************************************/
#define CPG_REGISTER_BASE_ADD            ((uintptr_t)0xE6150000UL)
#define CPG_REGISTER_COUNT               (30U)
#define CPG_REGISTER_STRIDE              ((uintptr_t)0x4U)

#define CPG_WPR                          (CPG_REGISTER_BASE_ADD + (uintptr_t)0x0000U)
#define CPG_SRCR(n)                      (CPG_REGISTER_BASE_ADD + (uintptr_t)0x2200U + ((uintptr_t)(n) * CPG_REGISTER_STRIDE))
#define CPG_SRSTCLR(n)                   (CPG_REGISTER_BASE_ADD + (uintptr_t)0x2280U + ((uintptr_t)(n) * CPG_REGISTER_STRIDE))
#define CPG_MSTPCR(n)                    (CPG_REGISTER_BASE_ADD + (uintptr_t)0x2D00U + ((uintptr_t)(n) * CPG_REGISTER_STRIDE))
#define CPG_RAHSR(n)                     (CPG_REGISTER_BASE_ADD + (uintptr_t)0x2D80U + ((uintptr_t)(n) * CPG_REGISTER_STRIDE))
#define CPG_MSTPSR(n)                    (CPG_REGISTER_BASE_ADD + (uintptr_t)0x2E00U + ((uintptr_t)(n) * CPG_REGISTER_STRIDE))

typedef struct
{
    uint8_t reg_no;  /* 0..29 */
    uint8_t bit_no;  /* 0..31 */
} mstpcr_t;

/* MSTPCR0 */
#define MSTPCR_MODULE_3DGFX              ((mstpcr_t){0U,  0U})
#define MSTPCR_MODULE_VISION_SFM_PP      ((mstpcr_t){0U,  5U})
#define MSTPCR_MODULE_VISION_SFM_PS      ((mstpcr_t){0U,  7U})
#define MSTPCR_MODULE_VISION_OF          ((mstpcr_t){0U,  9U})
#define MSTPCR_MODULE_ISP0               ((mstpcr_t){0U, 16U})
#define MSTPCR_MODULE_ISP1               ((mstpcr_t){0U, 17U})
#define MSTPCR_MODULE_IMP_CNN            ((mstpcr_t){0U, 22U})
#define MSTPCR_MODULE_IMP_CNN_SPMC       ((mstpcr_t){0U, 23U})
#define MSTPCR_MODULE_IMP_CORE0          ((mstpcr_t){0U, 24U})
#define MSTPCR_MODULE_IMP_CORE1          ((mstpcr_t){0U, 25U})
#define MSTPCR_MODULE_IMP_DMAC0          ((mstpcr_t){0U, 26U})
#define MSTPCR_MODULE_IMP_PSC            ((mstpcr_t){0U, 27U})

/* MSTPCR1 */
#define MSTPCR_MODULE_IMP_CORE2          ((mstpcr_t){1U,  3U})
#define MSTPCR_MODULE_IMP_CORE3          ((mstpcr_t){1U,  4U})
#define MSTPCR_MODULE_IMP_DMAC1          ((mstpcr_t){1U,  5U})
#define MSTPCR_MODULE_IMP_DTA            ((mstpcr_t){1U, 16U})
#define MSTPCR_MODULE_IMP_AXI_SLAVE      ((mstpcr_t){1U, 18U})
#define MSTPCR_MODULE_IMP_SPMI           ((mstpcr_t){1U, 20U})
#define MSTPCR_MODULE_ADG                ((mstpcr_t){1U, 22U})
#define MSTPCR_MODULE_ADVFS_CTRL         ((mstpcr_t){1U, 23U})

/* MSTPCR2 */
#define MSTPCR_MODULE_AVB0               ((mstpcr_t){2U, 11U})
#define MSTPCR_MODULE_AVB1               ((mstpcr_t){2U, 12U})
#define MSTPCR_MODULE_AVB2               ((mstpcr_t){2U, 13U})

/* MSTPCR3 */
#define MSTPCR_MODULE_CANFD              ((mstpcr_t){3U, 28U})
#define MSTPCR_MODULE_CRYPTO             ((mstpcr_t){3U, 29U})
#define MSTPCR_MODULE_CSI40_RX0          ((mstpcr_t){3U, 31U})

/* MSTPCR4 */
#define MSTPCR_MODULE_CSI40_RX1          ((mstpcr_t){4U,  0U})
#define MSTPCR_MODULE_LPDDR_CH0          ((mstpcr_t){4U,  9U})
#define MSTPCR_MODULE_LPDDR_CH1          ((mstpcr_t){4U, 10U})
#define MSTPCR_MODULE_DU                 ((mstpcr_t){4U, 11U})
#define MSTPCR_MODULE_DOC                ((mstpcr_t){4U, 14U})
#define MSTPCR_MODULE_DSI_TX0            ((mstpcr_t){4U, 15U})
#define MSTPCR_MODULE_DSI_TX1            ((mstpcr_t){4U, 16U})

/* MSTPCR5 */
#define MSTPCR_MODULE_FLEXRAY            ((mstpcr_t){5U, 13U})
#define MSTPCR_MODULE_HSCIF0             ((mstpcr_t){5U, 14U})
#define MSTPCR_MODULE_HSCIF1             ((mstpcr_t){5U, 15U})
#define MSTPCR_MODULE_HSCIF2             ((mstpcr_t){5U, 16U})
#define MSTPCR_MODULE_HSCIF3             ((mstpcr_t){5U, 17U})
#define MSTPCR_MODULE_I2C0               ((mstpcr_t){5U, 18U})
#define MSTPCR_MODULE_I2C1               ((mstpcr_t){5U, 19U})
#define MSTPCR_MODULE_I2C2               ((mstpcr_t){5U, 20U})
#define MSTPCR_MODULE_I2C3               ((mstpcr_t){5U, 21U})
#define MSTPCR_MODULE_I2C4               ((mstpcr_t){5U, 22U})
#define MSTPCR_MODULE_I2C5               ((mstpcr_t){5U, 23U})

/* MSTPCR6 */
#define MSTPCR_MODULE_IPC                ((mstpcr_t){6U,  0U})
#define MSTPCR_MODULE_ISP_SEL0           ((mstpcr_t){6U, 12U})
#define MSTPCR_MODULE_ISP_SEL1           ((mstpcr_t){6U, 13U})
#define MSTPCR_MODULE_IVCP1E             ((mstpcr_t){6U, 16U})
#define MSTPCR_MODULE_MSIOF0             ((mstpcr_t){6U, 18U})
#define MSTPCR_MODULE_MSIOF1             ((mstpcr_t){6U, 19U})
#define MSTPCR_MODULE_MSIOF2             ((mstpcr_t){6U, 20U})
#define MSTPCR_MODULE_MSIOF3             ((mstpcr_t){6U, 21U})
#define MSTPCR_MODULE_MSIOF4             ((mstpcr_t){6U, 22U})
#define MSTPCR_MODULE_MSIOF5             ((mstpcr_t){6U, 23U})
#define MSTPCR_MODULE_PCIEC0             ((mstpcr_t){6U, 24U})
#define MSTPCR_MODULE_PCIEC1             ((mstpcr_t){6U, 25U})
#define MSTPCR_MODULE_PWM                ((mstpcr_t){6U, 28U})
#define MSTPCR_MODULE_RPC                ((mstpcr_t){6U, 29U})
#define MSTPCR_MODULE_RTDMAC0            ((mstpcr_t){6U, 30U})
#define MSTPCR_MODULE_RTDMAC1            ((mstpcr_t){6U, 31U})

/* MSTPCR7 */
#define MSTPCR_MODULE_RTDMAC2            ((mstpcr_t){7U, 0U})
#define MSTPCR_MODULE_RTDMAC3            ((mstpcr_t){7U, 1U})
#define MSTPCR_MODULE_SCIF0              ((mstpcr_t){7U, 2U})
#define MSTPCR_MODULE_SCIF1              ((mstpcr_t){7U, 3U})
#define MSTPCR_MODULE_SCIF3              ((mstpcr_t){7U, 4U})
#define MSTPCR_MODULE_SCIF4              ((mstpcr_t){7U, 5U})
#define MSTPCR_MODULE_SDHI               ((mstpcr_t){7U, 6U})
#define MSTPCR_MODULE_SECURE_ROM         ((mstpcr_t){7U, 7U})
#define MSTPCR_MODULE_SYSDMAC1           ((mstpcr_t){7U, 9U})
#define MSTPCR_MODULE_SYSDMAC2           ((mstpcr_t){7U,10U})
#define MSTPCR_MODULE_TMU0               ((mstpcr_t){7U,13U})
#define MSTPCR_MODULE_TMU1               ((mstpcr_t){7U,14U})
#define MSTPCR_MODULE_TMU2               ((mstpcr_t){7U,15U})
#define MSTPCR_MODULE_TMU3               ((mstpcr_t){7U,16U})
#define MSTPCR_MODULE_TMU4               ((mstpcr_t){7U,17U})
#define MSTPCR_MODULE_TPU                ((mstpcr_t){7U,18U})

/* MSTPCR9 */
#define MSTPCR_MODULE_WCRC0              ((mstpcr_t){9U, 3U})
#define MSTPCR_MODULE_WCRC1              ((mstpcr_t){9U, 4U})
#define MSTPCR_MODULE_WCRC2              ((mstpcr_t){9U, 5U})
#define MSTPCR_MODULE_WCRC3              ((mstpcr_t){9U, 6U})
#define MSTPCR_MODULE_WDT                ((mstpcr_t){9U, 7U})
#define MSTPCR_MODULE_CMT0               ((mstpcr_t){9U, 10U})
#define MSTPCR_MODULE_CMT1               ((mstpcr_t){9U, 11U})
#define MSTPCR_MODULE_CMT2               ((mstpcr_t){9U, 12U})
#define MSTPCR_MODULE_CMT3               ((mstpcr_t){9U, 13U})
#define MSTPCR_MODULE_PFC0_DOMAIN0       ((mstpcr_t){9U, 15U}) // For GPIO Group 0, GPIO Group 1
#define MSTPCR_MODULE_PFC1_DOMAIN0       ((mstpcr_t){9U, 16U}) // For GPIO Group 2, GPIO Group 3
#define MSTPCR_MODULE_PFC2_DOMAIN0       ((mstpcr_t){9U, 17U}) // For GPIO Group 4, GPIO Group 5, GPIO Group 6, GPIO Group 7
#define MSTPCR_MODULE_PFC3_DOMAIN0       ((mstpcr_t){9U, 18U}) // For GPIO Group 8
#define MSTPCR_MODULE_TSC1234            ((mstpcr_t){9U, 19U})
#define MSTPCR_MODULE_SUCMT              ((mstpcr_t){9U, 20U})

/******************************************************************************
 *                            PFC Configuration                               *
 ******************************************************************************/
/* PFC base adrress */
#define PFC_BASE_OFFSET                  0x000U // Access PFC hardware IP via Bus Domain 0
#define PFC_GR_NUM                       9U

#define PFC_GR_0                         (0xE6050000UL + PFC_BASE_OFFSET)
#define PFC_GR_1                         (0xE6050800UL + PFC_BASE_OFFSET)
#define PFC_GR_2                         (0xE6058000UL + PFC_BASE_OFFSET)
#define PFC_GR_3                         (0xE6058800UL + PFC_BASE_OFFSET)
#define PFC_GR_4                         (0xE6060000UL + PFC_BASE_OFFSET)
#define PFC_GR_5                         (0xE6060800UL + PFC_BASE_OFFSET)
#define PFC_GR_6                         (0xE6061000UL + PFC_BASE_OFFSET)
#define PFC_GR_7                         (0xE6061800UL + PFC_BASE_OFFSET)
#define PFC_GR_8                         (0xE6068000UL + PFC_BASE_OFFSET)

static const uint32_t pfc_gr_base[PFC_GR_NUM] =
{
    PFC_GR_0,
    PFC_GR_1,
    PFC_GR_2,
    PFC_GR_3,
    PFC_GR_4,
    PFC_GR_5,
    PFC_GR_6,
    PFC_GR_7,
    PFC_GR_8
};

/**
 * @brief PFC groups enumeration.
 *
 * Defines groups of pins for pin function control.
 */
typedef enum e_rcar_pfc_group
{
    RCAR_PFC_GROUP_00 = 0x00,           ///< PFC Group 00
    RCAR_PFC_GROUP_01 = 0x01,           ///< PFC Group 01
    RCAR_PFC_GROUP_02 = 0x02,           ///< PFC Group 02
    RCAR_PFC_GROUP_03 = 0x03,           ///< PFC Group 03
    RCAR_PFC_GROUP_04 = 0x04,           ///< PFC Group 04
    RCAR_PFC_GROUP_05 = 0x05,           ///< PFC Group 05
    RCAR_PFC_GROUP_06 = 0x06,           ///< PFC Group 06
    RCAR_PFC_GROUP_07 = 0x07,           ///< PFC Group 07
    RCAR_PFC_GROUP_08 = 0x08,           ///< PFC Group 08
    RCAR_PFC_GROUP_MAX,
} rcar_pfc_group_t;

/******************************************************************************
 *                           GPIO Configuration                               *
 ******************************************************************************/
/* GPIO Bus Domain:
 * By default: use Bus Domain 0.
 */
#define BUS_DOMAIN_0                     0x0
#define BUS_DOMAIN_1                     0x2000
#define BUS_DOMAIN_2                     0x4000
#define BUS_DOMAIN_3                     0x6000

/* GPIO base adrress */
#define GPIO_BASE_OFFSET                 0x0180U // Access GPIO hardware IP via Bus Domain 0
#define GPIO_GR_NUM                      PFC_GR_NUM

#define GPIO_GR_0                        (0xE6050000UL + GPIO_BASE_OFFSET)
#define GPIO_GR_1                        (0xE6050800UL + GPIO_BASE_OFFSET)
#define GPIO_GR_2                        (0xE6058000UL + GPIO_BASE_OFFSET)
#define GPIO_GR_3                        (0xE6058800UL + GPIO_BASE_OFFSET)
#define GPIO_GR_4                        (0xE6060000UL + GPIO_BASE_OFFSET)
#define GPIO_GR_5                        (0xE6060800UL + GPIO_BASE_OFFSET)
#define GPIO_GR_6                        (0xE6061000UL + GPIO_BASE_OFFSET)
#define GPIO_GR_7                        (0xE6061800UL + GPIO_BASE_OFFSET)
#define GPIO_GR_8                        (0xE6068000UL + GPIO_BASE_OFFSET)

/* GPIO register: offset address */
#define GP_IOINTSEL                      0x000U
#define GP_INOUTSEL                      0x004U
#define GP_OUTDT                         0x008U
#define GP_INDT                          0x00CU
#define GP_INTDT                         0x010U
#define GP_INTCLR                        0x014U
#define GP_INTMSK                        0x018U
#define GP_MSKCLR                        0x01CU
#define GP_POSNEG                        0x020U
#define GP_EDGLEVEL                      0x024U
#define GP_OUTDTSEL                      0x040U
#define GP_BOTHEDGE                      0x04CU
#define GP_INEN                          0x050U

static const uint32_t gpio_gr_base[GPIO_GR_NUM] =
{
    GPIO_GR_0,
    GPIO_GR_1,
    GPIO_GR_2,
    GPIO_GR_3,
    GPIO_GR_4,
    GPIO_GR_5,
    GPIO_GR_6,
    GPIO_GR_7,
    GPIO_GR_8
};

/******************************************************************************
 *                           SCIF/HSCIF Configuration                         *
 ******************************************************************************/
#ifndef SERIAL_LOG_BAUDRATE
    #define SERIAL_LOG_BAUDRATE 115200
#endif

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

static const uint32_t serial_channels_arr[] = {
    0xE6E60000, // SCIF0
    0xE6E68000, // SCIF1
    0x0,        // Unsupported
    0xE6C50000, // SCIF3
    0xE6C40000, // SCIF4
    0xE6540000, // HSCIF0
    0xE6550000, // HSCIF1
    0xE6560000, // HSCIF2
    0xE66A0000  // HSCIF3
};

static const e_module_id_t dev_to_module_list[] = {
    MODULE_SCIF0,
    MODULE_SCIF1,
    MODULE_INVALID,
    MODULE_SCIF3,
    MODULE_SCIF4,
    MODULE_HSCIF0,
    MODULE_HSCIF1,
    MODULE_HSCIF2,
    MODULE_HSCIF3,
};

/******************************************************************************
 *                           PWM Configuration                         *
 ******************************************************************************/
#define NSEC_PER_SEC    1000000000ULL

#define PWM_BASE(ch)   (0xE6E30000UL + ((uint32_t)(ch) * 0x1000UL))

#define RCAR_PWM_MAX_DIVISION    24U
#define RCAR_PWM_MAX_CYCLE       1023U

/* Registers */
#define RCAR_PWMCR              0x00U
#define RCAR_PWMCNT             0x04U

/* PWMCR */
#define RCAR_PWMCR_CC0_SHIFT    16U
#define RCAR_PWMCR_CC0_MASK     (0xFU << RCAR_PWMCR_CC0_SHIFT)

#define RCAR_PWMCR_CCMD         (1UL << 15)
#define RCAR_PWMCR_SYNC         (1UL << 11)
#define RCAR_PWMCR_SS0          (1UL << 4)
#define RCAR_PWMCR_EN0          (1UL << 0)

/* PWMCNT */
#define RCAR_PWMCNT_CYC0_SHIFT  16U
#define RCAR_PWMCNT_CYC0_MASK   (0x3FFUL << RCAR_PWMCNT_CYC0_SHIFT)

#define RCAR_PWMCNT_PH0_SHIFT   0U
#define RCAR_PWMCNT_PH0_MASK    (0x3FFUL << RCAR_PWMCNT_PH0_SHIFT)

/******************************************************************************
 *                              I2C Configuration                             *
 ******************************************************************************/
#define I2C_INVALID_ADDR           0x0
#define I2C_OPEN                                (0x00000001ULL)
#define DMA_BUFFER_START_OFFSET                 1  ///< DMA buffer start offset (after PIO byte)
#define MAX_I2C_UNITS                           7
#define MAX_DMAC_UNITS                          4
#define ICMAR_MASK_READ                         ((uint32_t)0xFF)
#define ICMAR_MASK_WRITE                        ((uint32_t)0xFE)
#define ICMSR_MASK                              ((uint32_t)0x7F)
#define ICMCR_CLEAR                             ((uint32_t)0x80)
#define ICSSR_MASK                              ((uint32_t)0x7F)

typedef enum {
    R_I2C_IF0 = 0,  /**< channel 0 */
    R_I2C_IF1,      /**< channel 1 */
    R_I2C_IF2,      /**< channel 2 */
    R_I2C_IF3,      /**< channel 3 */
    R_I2C_IF4,      /**< channel 4 */
    R_I2C_IF5,      /**< channel 5 */
    R_I2C_LAST      /**< delimiter */
} r_i2c_Unit_t;

/* R-Car V4H I2C base addresses (I2C0..I2C5) */
#define I2C_BASE_TABLE_INIT                                               {                                                                         [R_I2C_IF0] = 0xE6500000UL, [R_I2C_IF1] = 0xE6508000UL,               [R_I2C_IF2] = 0xE6510000UL, [R_I2C_IF3] = 0xE66D0000UL,               [R_I2C_IF4] = 0xE66D8000UL, [R_I2C_IF5] = 0xE66E0000UL            }

#define I2C_INTID_TABLE_INIT  { INTID_I2C_IF0, \
            INTID_I2C_IF1, INTID_I2C_IF2, INTID_I2C_IF3,      \
            INTID_I2C_IF4, INTID_I2C_IF5 }

#define I2C_MAX_CHANNELS          6U

/* Offset I2C registers */
#define R_I2C_ICSCR       0x00UL
#define R_I2C_ICMCR       0x04UL
#define R_I2C_ICSSR       0x08UL
#define R_I2C_ICMSR       0x0cUL
#define R_I2C_ICSIER      0x10UL
#define R_I2C_ICMIER      0x14UL
#define R_I2C_ICCCR       0x18UL
#define R_I2C_ICSAR       0x1cUL
#define R_I2C_ICMAR       0x20UL
#define R_I2C_ICTXD       0x24UL
#define R_I2C_ICRXD       0x24UL
#define R_I2C_ICCCR2      0x28UL
#define R_I2C_ICMPR       0x2cUL
#define R_I2C_ICHPR       0x30UL
#define R_I2C_ICLPR       0x34UL
#define R_I2C_ICFBSCR     0x38UL
#define R_I2C_ICDMAER     0x3CUL

#define R_I2C_ICSCR_SCSS_BIT    (1UL << 4)
#define R_I2C_ICSCR_SDBS_BIT    (1UL << 3)
#define R_I2C_ICSCR_SIE_BIT     (1UL << 2)
#define R_I2C_ICSCR_GCAE_BIT    (1UL << 1)
#define R_I2C_ICSCR_FNA_BIT     (1UL << 0)

#define R_I2C_ICSSR_GCAR_BIT    (1UL << 6)
#define R_I2C_ICSSR_STM_BIT     (1UL << 5)
#define R_I2C_ICSSR_SSR_BIT     (1UL << 4)
#define R_I2C_ICSSR_SDE_BIT     (1UL << 3)
#define R_I2C_ICSSR_SDT_BIT     (1UL << 2)
#define R_I2C_ICSSR_SDR_BIT     (1UL << 1)
#define R_I2C_ICSSR_SAR_BIT     (1UL << 0)

#define R_I2C_ICSIER_SSRE_BIT    (1UL << 4)
#define R_I2C_ICSIER_SDEE_BIT    (1UL << 3)
#define R_I2C_ICSIER_SDTE_BIT    (1UL << 2)
#define R_I2C_ICSIER_SDRE_BIT    (1UL << 1)
#define R_I2C_ICSIER_SARE_BIT    (1UL << 0)

#define R_I2C_ICSAR_SADD0_MASK    (0x7FUL << 0)

#define R_I2C_ICMCR_MDBS_BIT    (1UL << 7)
#define R_I2C_ICMCR_FSCL_BIT    (1UL << 6)
#define R_I2C_ICMCR_FSDA_BIT    (1UL << 5)
#define R_I2C_ICMCR_OBPC_BIT    (1UL << 4)
#define R_I2C_ICMCR_MIE_BIT     (1UL << 3)
#define R_I2C_ICMCR_TSBE_BIT    (1UL << 2)
#define R_I2C_ICMCR_FSB_BIT     (1UL << 1)
#define R_I2C_ICMCR_ESG_BIT     (1UL << 0)

#define R_I2C_ICMSR_MNR_BIT    (1UL << 6)
#define R_I2C_ICMSR_MAL_BIT    (1UL << 5)
#define R_I2C_ICMSR_MST_BIT    (1UL << 4)
#define R_I2C_ICMSR_MDE_BIT    (1UL << 3)
#define R_I2C_ICMSR_MDT_BIT    (1UL << 2)
#define R_I2C_ICMSR_MDR_BIT    (1UL << 1)
#define R_I2C_ICMSR_MAT_BIT    (1UL << 0)

#define R_I2C_ICMIER_MNRE_BIT    (1UL << 6)
#define R_I2C_ICMIER_MALE_BIT    (1UL << 5)
#define R_I2C_ICMIER_MSTE_BIT    (1UL << 4)
#define R_I2C_ICMIER_MDEE_BIT    (1UL << 3)
#define R_I2C_ICMIER_MDTE_BIT    (1UL << 2)
#define R_I2C_ICMIER_MDRE_BIT    (1UL << 1)
#define R_I2C_ICMIER_MATE_BIT    (1UL << 0)

#define R_I2C_ICMAR_SADD1_POS     (1U)
#define R_I2C_ICMAR_SADD1_MASK    (0x7FUL << R_I2C_ICMAR_SADD1_POS)

#define R_I2C_ICMAR_STM1_BIT      (1UL << 0)

/* ICCCR */
#define R_I2C_ICCCR_SCGD_POS     (3U)
#define R_I2C_ICCCR_SCGD_MASK    (0x3FUL << R_I2C_ICCCR_SCGD_POS)

#define R_I2C_ICCCR_CDF_POS      (0U)
#define R_I2C_ICCCR_CDF_MASK     (0x07UL << R_I2C_ICCCR_CDF_POS)

/* ICRXD */
#define R_I2C_ICRXD_RXD_POS      (0U)
#define R_I2C_ICRXD_RXD_MASK     (0xFFUL << R_I2C_ICRXD_RXD_POS)

/* ICTXD */
#define R_I2C_ICTXD_TXD_POS      (0U)
#define R_I2C_ICTXD_TXD_MASK     (0xFFUL << R_I2C_ICTXD_TXD_POS)

/* ICCCR2 */
#define R_I2C_ICCCR2_FMPE_BIT     (1UL << 7)
#define R_I2C_ICCCR2_CDFD_BIT     (1UL << 2)
#define R_I2C_ICCCR2_HLSE_BIT     (1UL << 1)
#define R_I2C_ICCCR2_SME_BIT      (1UL << 0)

/* ICMPR */
#define R_I2C_ICMPR_SMD_POS       (0U)
#define R_I2C_ICMPR_SMD_MASK      (0xFFUL << R_I2C_ICMPR_SMD_POS)

/* ICHPR */
#define R_I2C_ICHPR_SCHD_POS      (0U)
#define R_I2C_ICHPR_SCHD_MASK     (0xFFFFUL << R_I2C_ICHPR_SCHD_POS)

/* ICLPR */
#define R_I2C_ICLPR_SCLD_POS      (0U)
#define R_I2C_ICLPR_SCLD_MASK     (0xFFFFUL << R_I2C_ICLPR_SCLD_POS)

/* ICDMAER */
#define R_I2C_ICDMAER_MDMACTS_POS      (24U)
#define R_I2C_ICDMAER_MDMACTS_MASK     (0xFFUL << R_I2C_ICDMAER_MDMACTS_POS)

#define R_I2C_ICDMAER_RMDMATS_POS      (16U)
#define R_I2C_ICDMAER_RMDMATS_MASK     (0xFFUL << R_I2C_ICDMAER_RMDMATS_POS)

#define R_I2C_ICDMAER_TMDMATS_POS      (8U)
#define R_I2C_ICDMAER_TMDMATS_MASK     (0xFFUL << R_I2C_ICDMAER_TMDMATS_POS)

#define R_I2C_ICDMAER_TMDMACE_BIT      (1UL << 7)
#define R_I2C_ICDMAER_RMDMACE_BIT      (1UL << 6)

#define R_I2C_ICDMAER_RSDMAE_BIT       (1UL << 3)
#define R_I2C_ICDMAER_TSDMAE_BIT       (1UL << 2)
#define R_I2C_ICDMAER_RMDMAE_BIT       (1UL << 1)
#define R_I2C_ICDMAER_TMDMAE_BIT       (1UL << 0)


/* ICFBSCR */
#define R_I2C_ICFBSCR_SRFBSC_POS       (24U)
#define R_I2C_ICFBSCR_SRFBSC_MASK      (0x1FUL << R_I2C_ICFBSCR_SRFBSC_POS)

#define R_I2C_ICFBSCR_STFBSC_POS       (16U)
#define R_I2C_ICFBSCR_STFBSC_MASK      (0x1FUL << R_I2C_ICFBSCR_STFBSC_POS)

#define R_I2C_ICFBSCR_FBSC_POS         (0U)
#define R_I2C_ICFBSCR_FBSC_MASK        (0x1FUL << R_I2C_ICFBSCR_FBSC_POS)

#define R_I2C_MNR_BIT   (1UL << 6)
#define R_I2C_MAL_BIT   (1UL << 5)
#define R_I2C_MST_BIT   (1UL << 4)
#define R_I2C_MDE_BIT   (1UL << 3)
#define R_I2C_MDT_BIT   (1UL << 2)
#define R_I2C_MDR_BIT   (1UL << 1)
#define R_I2C_MAT_BIT   (1UL << 0)

#define R_I2C_ESG_BIT   (1UL << 0)

#define R_I2C_GCAR      (1UL << 6)
#define R_I2C_STM       (1UL << 5)
#define R_I2C_SSR       (1UL << 4)
#define R_I2C_SDE       (1UL << 3)
#define R_I2C_SDT       (1UL << 2)
#define R_I2C_SDR       (1UL << 1)
#define R_I2C_SAR       (1UL << 0)

#define R_I2C_SDBS      (1UL << 3)
#define R_I2C_SIE       (1UL << 2)
#define R_I2C_GCAE      (1UL << 1)
#define R_I2C_FNA       (1UL << 0)

#define R_I2C_MDMACTSZ(x)    ((((x)-1)&0xFF) << 24)
#define R_I2C_RMDMATSZ(x)    ((((x)==256?0:(x))&0xFF) << 16)
#define R_I2C_TMDMATSZ(x)    ((((x)==256?0:(x))&0xFF) << 8)
#define R_I2C_TMDMACE        (1UL << 7)
#define R_I2C_RMDMACE        (1UL << 6)
#define R_I2C_RMDMAE         (1UL << 1)
#define R_I2C_TMDMAE         (1UL << 0)


#define R_I2C_FSDA_BIT (1UL << 5)

/******************************************************************************
 *                              SPI Configuration                             *
 ******************************************************************************/
/* SPI log enable */
#define SPI_CFG_LOG_ENABLE 1
/* SPI log disable */
// #define SPI_CFG_LOG_ENABLE 0

typedef enum e_spi_channel
{
    SPI_CHANNEL_0 = 0U,
    SPI_CHANNEL_1,
    SPI_CHANNEL_2,
    SPI_CHANNEL_3,
    SPI_CHANNEL_4,
    SPI_CHANNEL_5,
    SPI_CHANNEL_MAX
} spi_channel_t;

#define SPI_HW_API_TABLE_INIT                       \
    {                                               \
        [SPI_CHANNEL_0] = &g_spi_msiof_api,         \
        [SPI_CHANNEL_1] = &g_spi_msiof_api,         \
        [SPI_CHANNEL_2] = &g_spi_msiof_api,         \
        [SPI_CHANNEL_3] = &g_spi_msiof_api,         \
        [SPI_CHANNEL_4] = &g_spi_msiof_api,         \
        [SPI_CHANNEL_5] = &g_spi_msiof_api           \
    }
#define PLL5VCO_FREQ_HZ             3200000000ULL
#define SPI_MAX_CHANNELS            6U
#define MSIOF_MAX_CHANNELS          6U
#define MSIOF_MAX_FREQ_HZ           40000000UL
#define MSIOF_FIFO_DEPTH            256U

#define MSIOF_MSOCKCR               0xE615087CUL
#define MSIOF0_BASE_ADDR            0xE6E90000UL
#define MSIOF1_BASE_ADDR            0xE6EA0000UL
#define MSIOF2_BASE_ADDR            0xE6C00000UL
#define MSIOF3_BASE_ADDR            0xE6C10000UL
#define MSIOF4_BASE_ADDR            0xE6C20000UL
#define MSIOF5_BASE_ADDR            0xE6C28000UL

#define MSIOF_BASE_ADDR_TABLE_INIT  { MSIOF0_BASE_ADDR, \
            MSIOF1_BASE_ADDR, MSIOF2_BASE_ADDR,         \
            MSIOF3_BASE_ADDR, MSIOF4_BASE_ADDR, MSIOF5_BASE_ADDR }

#define MSIOF_INTID_TABLE_INIT  { INTID_MSIOF_CH0, \
            INTID_MSIOF_CH1, INTID_MSIOF_CH2,      \
            INTID_MSIOF_CH3, INTID_MSIOF_CH4, INTID_MSIOF_CH5 }

/* MSIOF master clock control register */
/* Maximum SPI frequency is 40 MHz with SITSCR, SIRSCR equal 0*/
/* SPI clock = PLL5VCO / (2 * 2 * (1 + DIV) * (1 + BRPS) * 2^(1 + BRDV)) */
/*           = 800 MHZ / ((1 + DIV) * (1 + BRPS) * 2^(1 + BRDV)) */
#define MSIOF_MSOCKCR_DIV       9U
#define MSIOF_CLOCK_HZ (PLL5VCO_FREQ_HZ / (2U * 2U * (1U + MSIOF_MSOCKCR_DIV))) 
#define MSIOF_MSOCKCR_DIV_MASK  (31UL << 0)
#define MSIOF_DIV_MAX           31U
/* Clock before the MSOCKCR divider: PLL5VCO / 4 */
#define MSIOF_PARENT_CLK_HZ     (PLL5VCO_FREQ_HZ / 4U)

#define MSIOF_BRPS_MAX       31U
#define MSIOF_BRDV_MAX       4U

/* MSIOF transmit mode registers */
#define MSIOF_SITMDR1   0x00U
#define MSIOF_SITMDR2   0x04U
#define MSIOF_SITMDR3   0x08U

/* MSIOF receive mode registers */
#define MSIOF_SIRMDR1   0x10U
#define MSIOF_SIRMDR2   0x14U
#define MSIOF_SIRMDR3   0x18U

/* MSIOF transmit clock select registers */
#define MSIOF_SITSCR    0x20U

/* MSIOF receive clock select registers */
#define MSIOF_SIRSCR    0x22U

/* MSIOF control registers */
#define MSIOF_SICTR     0x28U

/* MSIOF FIFO control registers */
#define MSIOF_SIFCTR    0x30U

/* MSIOF status registers */
#define MSIOF_SISTR     0x40U

/* MSIOF interrupt enable registers */
#define MSIOF_SIIER     0x44U

/* MSIOF transmit FIFO data registers */
#define MSIOF_SITFDR    0x50U

/* MSIOF receive FIFO data registers */
#define MSIOF_SIRFDR    0x60U

#define MSIOF_SITDR1    0x48U
#define MSIOF_SITDR2    0x4CU
#define MSIOF_SIRDR1    0x58U
#define MSIOF_SIRDR2    0x5CU

#define MSIOF_SITMDR1_TRMD              (1UL << 31)
#define MSIOF_SITMDR1_PCON              (1UL << 30)
#define MSIOF_SITMDR1_SYNCMD_MASK       (3UL << 28)
#define MSIOF_SITMDR1_SYNCMD_SPI        (2UL << 28)
#define MSIOF_SITMDR1_SYNCCH_MASK       (3UL << 26)
#define MSIOF_SITMDR1_SYNCCH_0          (0UL << 26)
#define MSIOF_SITMDR1_SYNCCH_1          (1UL << 26)
#define MSIOF_SITMDR1_SYNCCH_2          (2UL << 26)
#define MSIOF_SITMDR1_SYNCAC            (1UL << 25)
#define MSIOF_SITMDR1_BITLSB            (1UL << 24)
#define MSIOF_SITMDR1_FLD_MASK          (3UL << 2)
#define MSIOF_SITMDR1_FLD_1             (1UL << 2)
#define MSIOF_SITMDR1_XXSTP             (1UL << 0)

#define MSIOF_SITMDR2_BITLEN_MASK       (0x1FUL << 24)
#define MSIOF_SITMDR2_BITLEN(bits)      (((uint32_t)((bits) - 1U) & 0x1FU) << 24)
#define MSIOF_SITMDR2_WDLEN_MASK        (0xFFUL << 16)
#define MSIOF_SITMDR2_WDLEN(words)      (((uint32_t)((words) - 1U) & 0xFFU) << 16)

#define MSIOF_SITSCR_BRPS_MASK          (0x1FU << 8)
#define MSIOF_SITSCR_BRPS(val)          ((((uint16_t)(val)) & 0x1FU) << 8)
#define MSIOF_SITSCR_BRDV_MASK          (0x07U << 0)
#define MSIOF_SITSCR_BRDV(val)          (((uint16_t)(val)) & 0x07U)
#define MSIOF_SIRSCR_BRPS(val)          MSIOF_SITSCR_BRPS(val)
#define MSIOF_SIRSCR_BRDV(val)          MSIOF_SITSCR_BRDV(val)

#define MSIOF_SICTR_TSCKIZ_SCK    (1UL << 31)
#define MSIOF_SICTR_TSCKIZ_POL    (1UL << 30)
#define MSIOF_SICTR_RSCKIZ_SCK    (1UL << 29)
#define MSIOF_SICTR_RSCKIZ_POL    (1UL << 28)
#define MSIOF_SICTR_TEDG          (1UL << 27)
#define MSIOF_SICTR_REDG          (1UL << 26)
#define MSIOF_SICTR_TXDIZ_MASK    (3UL << 22)
#define MSIOF_SICTR_TXDIZ_LOW     (0UL << 22)
#define MSIOF_SICTR_TSCKE         (1UL << 15)
#define MSIOF_SICTR_TFSE          (1UL << 14)
#define MSIOF_SICTR_TXE           (1UL << 9)
#define MSIOF_SICTR_RXE           (1UL << 8)
#define MSIOF_SICTR_TXRST         (1UL << 1)
#define MSIOF_SICTR_RXRST         (1UL << 0)

#define MSIOF_SISTR_TEOF          (1UL << 23)
#define MSIOF_SISTR_TFSERR        (1UL << 21)
#define MSIOF_SISTR_TFOVF         (1UL << 20)
#define MSIOF_SISTR_TFUDF         (1UL << 19)
#define MSIOF_SISTR_REOF          (1UL << 7)
#define MSIOF_SISTR_RFSERR        (1UL << 5)
#define MSIOF_SISTR_RFOVF         (1UL << 3)
#define MSIOF_SISTR_RFUDF         (1UL << 4)

#define MSIOF_SIIER_TDMAE         (1UL << 31)
#define MSIOF_SIIER_TFEMPE        (1UL << 29)
#define MSIOF_SIIER_TDREQE        (1UL << 28)
#define MSIOF_SIIER_TEOFE         (1UL << 23)
#define MSIOF_SIIER_TFESERRE      (1UL << 21)
#define MSIOF_SIIER_TFOVFE        (1UL << 20)
#define MSIOF_SIIER_TFUDFE        (1UL << 19)
#define MSIOF_SIIER_RDMAE         (1UL << 15)
#define MSIOF_SIIER_RFFULE        (1UL << 13)
#define MSIOF_SIIER_RDREQE        (1UL << 12)
#define MSIOF_SIIER_REOFE         (1UL << 7)
#define MSIOF_SIIER_RFSERRE       (1UL << 5)
#define MSIOF_SIIER_RFUDFE        (1UL << 4)
#define MSIOF_SIIER_RFOVFE        (1UL << 3)

/* MSIOF FIFO control register (SIFCTR) watermarks used for DMA requests */
#define MSIOF_SIFCTR_TFWM_MASK    (7UL << 29)
#define MSIOF_SIFCTR_TFWM_1       (7UL << 29)
#define MSIOF_SIFCTR_RFWM_MASK    (7UL << 13)
#define MSIOF_SIFCTR_RFWM_1       (0UL << 13)

/*
 * Debug switches. 1 = print status codes and registers on the console, 0 = silent.
 * They can also be set from the compiler command line (-DDMAC_DEBUG=1).
 */
#ifndef DMAC_DEBUG
#define DMAC_DEBUG                1   /* DMAC driver: failures + channel registers */
#endif
#ifndef MSIOF_DMA_DEBUG
#define MSIOF_DMA_DEBUG           1   /* MSIOF DMA transfer: MSIOF + DMAC registers */
#endif

/* MSIOF DMA transfer: DMAC instance / channels are set in spi_config_t */
#define MSIOF_DMA_RX_REQUEST_TABLE_INIT  { DMAC_REQUEST_MSIOF0_RX, DMAC_REQUEST_MSIOF1_RX, \
            DMAC_REQUEST_MSIOF2_RX, DMAC_REQUEST_MSIOF3_RX, DMAC_REQUEST_MSIOF4_RX, DMAC_REQUEST_MSIOF5_RX }
#define MSIOF_DMA_TX_REQUEST_TABLE_INIT  { DMAC_REQUEST_MSIOF0_TX, DMAC_REQUEST_MSIOF1_TX, \
            DMAC_REQUEST_MSIOF2_TX, DMAC_REQUEST_MSIOF3_TX, DMAC_REQUEST_MSIOF4_TX, DMAC_REQUEST_MSIOF5_TX }
#define MSIOF_DMA_ERROR_MASK      (MSIOF_SISTR_TFSERR | MSIOF_SISTR_TFOVF | MSIOF_SISTR_TFUDF | \
                                   MSIOF_SISTR_RFSERR | MSIOF_SISTR_RFOVF | MSIOF_SISTR_RFUDF)

/******************************************************************************
 *                           CAN/CANFD Configuration                          *
 ******************************************************************************/
#define CANFD_WAIT_LOOPS            100000U
#define CANFD_TX_BUFFERS_PER_CH     64U

#ifndef CANFD_DEBUG
#define CANFD_DEBUG                 1
#endif

#define CANFD_MAX_CHANNELS          8U
#define CANFD_MAX_PAYLOAD           64U
/* Clock seen by the CAN-FD bit timing. The CPG CANFDCKCR (programmed to 0x9 by the driver) gives an 80 MHz CAN-FD clock,
 * and the CAN core runs at half of it: 40 MHz. Measured on the board (frame time at CANFDCKCR=0x9 and 0x3F). */
#define CANFD_DEFAULT_CLOCK_HZ      40000000UL

#define CANFD_BASE_ADDR             0xE6660000UL

#define CANFD_IRQ_PRIORITY          3U

/* CPG: the CAN-FD clock (clkc) is set by CANFDCKCR. The MCAL Mcu config writes 0x9 for 80 MHz (Mcu_PBcfg.c). If nobody
 * programs it, it stays at its reset value (0x3F on this board) and the CAN clock is far too slow. */
#define CANFD_CPG_BASE              0xE6150000UL
#define CANFD_CPG_WPR               0x0000U
#define CANFD_CPG_CANFDCKCR         0x0878U
#define CANFD_CPG_CANFDCKCR_80MHZ   0x00000009UL

/* CFDGCFG / CFDGCTR / CFDGSTS */
#define CANFD_GCTR_GMDC_MASK        0x00000003UL
#define CANFD_GCTR_GMDC_OP          0x00000000UL
#define CANFD_GCTR_GMDC_RESET       0x00000001UL
#define CANFD_GSTS_GRAMINIT         0x00000008UL
#define CANFD_GSTS_MODE_MASK        0x00000007UL

/* CFDGAFLECTR */
#define CANFD_GAFLECTR_AFLDAE       0x00000100UL

/* CFDCnCTR / CFDCnSTS */
#define CANFD_CTR_CHMDC_MASK        0x00000007UL
#define CANFD_CTR_CHMDC_COM         0x00000000UL
#define CANFD_CTR_CHMDC_RESET       0x00000001UL
#define CANFD_CTR_CHMDC_HALT        0x00000002UL
#define CANFD_CTR_CTME              0x01000000UL
#define CANFD_CTR_CTMS_EXTERNAL     0x04000000UL
#define CANFD_CTR_CTMS_INTERNAL     0x06000000UL
#define CANFD_STS_MODE_MASK         0x00000007UL

/* CFDCnFDCFG */
#define CANFD_FDCFG_CLOE            0x40000000UL
#define CANFD_FDCFG_FDOE            0x10000000UL
#define CANFD_FDCFG_TDCE            0x00000200UL
#define CANFD_FDCFG_TDCO(x)         ((uint32_t)(x) << 16)

/* CFDRFCCa: RX FIFO enable, 4 messages depth, 64 bytes payload, interrupt on every received message */
#define CANFD_RFCC_RFE              0x00000001UL
#define CANFD_RFCC_RFIE             0x00000002UL
#define CANFD_RFCC_RFPLS_64         0x00000070UL
#define CANFD_RFCC_RFDC_4           0x00000100UL
#define CANFD_RFCC_RFIM_EVERY       0x00001000UL

/* CFDRFSTSa / CFDRFPCTRa */
#define CANFD_RFSTS_RFEMP           0x00000001UL
#define CANFD_RFSTS_RFIF            0x00000008UL
#define CANFD_RFSTS_KEEP_MASK       0x0001FF07UL    /* AND with the read value and write back: clears RFIF only */
#define CANFD_RFPCTR_NEXT           0x000000FFUL

/* CFDTMCi / CFDTMSTSi */
#define CANFD_TMC_TMTR              0x01U
#define CANFD_TMC_TMTAR             0x02U
#define CANFD_TMSTS_TMTRM           0x08U
#define CANFD_TMSTS_TMTRF_MASK      0x06U
#define CANFD_TMSTS_TMTRF_CMP       0x04U

/* CFDTMIDp / CFDRFIDx / CFDTMFDCTRp / CFDRFFDSTSx */
#define CANFD_ID_IDE                0x80000000UL
#define CANFD_ID_MASK               0x1FFFFFFFUL
#define CANFD_FDSTS_FDF             0x00000004UL
#define CANFD_FDSTS_BRS             0x00000002UL

/* Bit timing limits: nominal and data phase */
#define CANFD_NOM_MAX_BRP           1024U
#define CANFD_NOM_MAX_TSEG1         256U
#define CANFD_NOM_MAX_TSEG2         128U
#define CANFD_NOM_MAX_SJW           128U
#define CANFD_DAT_MAX_BRP           256U
#define CANFD_DAT_MAX_TSEG1         32U
#define CANFD_DAT_MAX_TSEG2         16U
#define CANFD_DAT_MAX_SJW           16U
#define CANFD_TDC_MIN_BITRATE       1000000UL
















/* Register offsets (common block) */
#define CANFD_CFDCnNCFG(n)          (0x0000U + ((n) * 0x10U))
#define CANFD_CFDCnCTR(n)           (0x0004U + ((n) * 0x10U))
#define CANFD_CFDCnSTS(n)           (0x0008U + ((n) * 0x10U))
#define CANFD_CFDCnERFL(n)          (0x000CU + ((n) * 0x10U))
#define CANFD_CFDGCFG               0x0084U
#define CANFD_CFDGCTR               0x0088U
#define CANFD_CFDGSTS               0x008CU
#define CANFD_CFDGAFLECTR           0x0098U
#define CANFD_CFDGAFLCFG(w)         (0x009CU + ((w) * 0x04U))
#define CANFD_CFDRMNB               0x00ACU
#define CANFD_CFDRFCC(a)            (0x00C0U + ((a) * 0x04U))
#define CANFD_CFDRFSTS(a)           (0x00E0U + ((a) * 0x04U))
#define CANFD_CFDRFPCTR(a)          (0x0100U + ((a) * 0x04U))
#define CANFD_CFDTMC(i)             (0x02D0U + (i))          /* 8 bit */
#define CANFD_CFDTMSTS(i)           (0x07D0U + (i))          /* 8 bit */
#define CANFD_CFDTMIEC(f)           (0x0F50U + ((f) * 0x04U)) /* TX buffer interrupt enable, 1 bit per buffer */
#define CANFD_CFDTHLCC(n)           (0x1200U + ((n) * 0x04U))
#define CANFD_CFDGFDCFG             0x1314U

/* Register offsets (CAN-FD block) */
#define CANFD_CFDCnDCFG(n)          (0x1400U + ((n) * 0x20U))
#define CANFD_CFDCnFDCFG(n)         (0x1404U + ((n) * 0x20U))
#define CANFD_CFDGAFLID(r)          (0x1800U + ((r) * 0x10U))
#define CANFD_CFDGAFLM(r)           (0x1804U + ((r) * 0x10U))
#define CANFD_CFDGAFLP0(r)          (0x1808U + ((r) * 0x10U))
#define CANFD_CFDGAFLP1(r)          (0x180CU + ((r) * 0x10U))
#define CANFD_CFDRFID(x)            (0x6000U + ((x) * 0x80U))
#define CANFD_CFDRFPTR(x)           (0x6004U + ((x) * 0x80U))
#define CANFD_CFDRFFDSTS(x)         (0x6008U + ((x) * 0x80U))
#define CANFD_CFDRFDF(x, d)         (0x600CU + ((x) * 0x80U) + ((d) * 0x04U))
#define CANFD_CFDTMID(p)            (0x10000U + ((p) * 0x80U))
#define CANFD_CFDTMPTR(p)           (0x10004U + ((p) * 0x80U))
#define CANFD_CFDTMFDCTR(p)         (0x10008U + ((p) * 0x80U))
#define CANFD_CFDTMDF(p, d)         (0x1000CU + ((p) * 0x80U) + ((d) * 0x04U))

/******************************************************************************
 *                             DMAC Configuration                             *
 ******************************************************************************/

#define DMAC_RT_DMAC0_BASE           0xFFC10000UL
#define DMAC_RT_DMAC1_BASE           0xFFC20000UL
#define DMAC_RT_DMAC2_BASE           0xFFD70000UL
#define DMAC_RT_DMAC3_BASE           0xFFD80000UL
#define DMAC_RT_DMACP0_BASE          0xFFD60000UL
#define DMAC_RT_DMACP1_BASE          0xFFD61000UL
#define DMAC_RT_DMACP2_BASE          0xFFD62000UL
#define DMAC_RT_DMACP3_BASE          0xFFD63000UL
#define DMAC_SYS_DMAC1_BASE          0xE7300000UL
#define DMAC_SYS_DMAC2_BASE          0xE7310000UL
#define DMAC_SYS_DMACP1_BASE         0xE7350000UL
#define DMAC_SYS_DMACP2_BASE         0xE7351000UL

/* =========================================================================
 * RT-DMAC Public/Common Register Offsets
 * Base: <RT-DMACP[m]>
 * ========================================================================= */
#define DMAC_RDMOR                   0x0060U
#define DMAC_RDMBUFMODE              0x00A4U
#define DMAC_RDMERRDET               0x00C0U
#define DMAC_RDMERRADR               0x00C4U
#define DMAC_RDMERRPID               0x00C8U
#define DMAC_RDMAPBEDC               0x00D0U
#define DMAC_RDMAPB_CH_PADDR         0x00D4U
#define DMAC_RDMAPB_CH_PWDATA        0x00D8U
#define DMAC_RDMAPB_PUBLIC_PADDR     0x00DCU
#define DMAC_RDMAPB_PUBLIC_PWDATA    0x00E0U
#define DMAC_RDMCMP_STATUS           0x00F0U
#define DMAC_RDMRATE_RD              0x00F4U
#define DMAC_RDMRATE_WR              0x00F8U


/* =========================================================================
 * RT-DMAC Channel Register Offsets
 *
 * Address:
 *   <RT-DMAC[m]> + (0x1000 * channel[n]) + offset
 * ========================================================================= */
#define DMAC_CH_STRIDE               0x1000U
#define DMAC_RDMSAR                  0x0000U
#define DMAC_RDMDAR                  0x0004U
#define DMAC_RDMTCR                  0x0008U
#define DMAC_RDMCHCR                 0x000CU
#define DMAC_RDMFIXSAR               0x0010U
#define DMAC_RDMFIXDAR               0x0014U
#define DMAC_RDMTCRB                 0x0018U
#define DMAC_RDMCHCRB                0x001CU
#define DMAC_RDMTSR                  0x0028U
#define DMAC_RDMTSRB                 0x0038U
#define DMAC_RDMRS                   0x0040U
#define DMAC_RDMBUFCR                0x0048U
#define DMAC_RDMDPBASE               0x0050U
#define DMAC_RDMDPCR                 0x0054U
#define DMAC_RDMDPEVTCR              0x0058U
#define DMAC_RDMDPEVTCNT             0x005CU
#define DMAC_RDMFIXDPBASE            0x0060U
#define DMAC_RDMDREQOS               0x0064U
#define DMAC_RDMREGIONID             0x0078U
#define DMAC_RDMCHID                 0x0080U
#define DMAC_RDMSEC                  0x00B0U
#define DMAC_RDMCHCLR                0x0100U
#define DMAC_RDMISTA                 0x0110U
#define DMAC_RDMADR40MODE            0x0114U


/* =========================================================================
 * SYS-DMAC Public/Common Register Offsets
 * Base: <SYS-DMACP[m]>
 * ========================================================================= */
#define DMAC_SDMOR                   0x0060U
#define DMAC_SDMERRDET               0x00C0U
#define DMAC_SDMERRADR               0x00C4U
#define DMAC_SDMERRPID               0x00C8U
#define DMAC_SDMAPBEDC               0x00D0U
#define DMAC_SDMAPB_CH_PADDR         0x00D4U
#define DMAC_SDMAPB_CH_PWDATA        0x00D8U
#define DMAC_SDMAPB_PUBLIC_PADDR     0x00DCU
#define DMAC_SDMAPB_PUBLIC_PWDATA    0x00E0U
#define DMAC_SDMDMCMP_STATUS         0x00F0U
#define DMAC_SDMRATE_RD              0x00F4U
#define DMAC_SDMRATE_WR              0x00F8U


/* =========================================================================
 * SYS-DMAC Channel Register Offsets
 *
 * Address:
 *   <SYS-DMAC[m]> + (0x1000 * channel[n]) + offset
 * ========================================================================= */
#define DMAC_SDMSAR                  0x0000U
#define DMAC_SDMDAR                  0x0004U
#define DMAC_SDMTCR                  0x0008U
#define DMAC_SDMCHCR                 0x000CU
#define DMAC_SDMFIXSAR               0x0010U
#define DMAC_SDMFIXDAR               0x0014U
#define DMAC_SDMTCRB                 0x0018U
#define DMAC_SDMCHCRB                0x001CU
#define DMAC_SDMTSR                  0x0028U
#define DMAC_SDMTSRB                 0x0038U
#define DMAC_SDMRS                   0x0040U
#define DMAC_SDMBUFCR                0x0048U
#define DMAC_SDMDPBASE               0x0050U
#define DMAC_SDMDPCR                 0x0054U
#define DMAC_SDMDPEVTCR              0x0058U
#define DMAC_SDMDPEVTCNT             0x005CU
#define DMAC_SDMFIXDPBASE            0x0060U
#define DMAC_SDMDREQOS               0x0064U
#define DMAC_SDMREGIONID             0x0078U
#define DMAC_SDMCHID                 0x0080U
#define DMAC_SDMSEC                  0x00B0U
#define DMAC_SDMCHCLR                0x0100U
#define DMAC_SDMISTA                 0x0110U
#define DMAC_SDMADR40MODE            0x0114U

/* RT-DMAC register bit definitions (shift/mask per field) */
/* RDMOR */
#define DMAC_RDMOR_PR_1_0                      (0x3U << 8)
#define DMAC_RDMOR_AE                          (1U << 2)
#define DMAC_RDMOR_DME                         (1U << 0)

/* RDMBUFMODE */
#define DMAC_RDMBUFMODE_BUFMODE                (1U << 0)

/* RDMERRDET */
#define DMAC_RDMERRDET_ERROR_DETECT            (1U << 0)

/* RDMERRADR */
#define DMAC_RDMERRADR_ERROR_ADDR_31_0         (0xFFFFFFFFU << 0)

/* RDMERRPID */
#define DMAC_RDMERRPID_ERROR_PID_31_0          (0xFFFFFFFFU << 0)

/* RDMAPBEDC */
#define DMAC_RDMAPBEDC_PWDATA_PUBLIC_ERR       (1U << 19)
#define DMAC_RDMAPBEDC_PADDR_PUBLIC_ERR        (1U << 18)
#define DMAC_RDMAPBEDC_PWDATA_CH_ERR           (1U << 17)
#define DMAC_RDMAPBEDC_PADDR_CH_ERR            (1U << 16)
#define DMAC_RDMAPBEDC_P_APBPUBLIC_ERR         (1U << 1)
#define DMAC_RDMAPBEDC_P_APBCH_ERR             (1U << 0)

/* RDMAPB_CH_PADDR */
#define DMAC_RDMAPB_CH_PADDR_PADDR_31_0        (0xFFFFFFFFU << 0)

/* RDMAPB_CH_PWDATA */
#define DMAC_RDMAPB_CH_PWDATA_PWDATA_31_0      (0xFFFFFFFFU << 0)

/* RDMAPB_PUBLIC_PADDR */
#define DMAC_RDMAPB_PUBLIC_PADDR_PADDR_31_0    (0xFFFFFFFFU << 0)

/* RDMAPB_PUBLIC_PWDATA */
#define DMAC_RDMAPB_PUBLIC_PWDATA_PWDATA_31_0  (0xFFFFFFFFU << 0)

/* RDMCMP_STATUS */
#define DMAC_RDMCMP_STATUS_EN                  (1U << 31)
#define DMAC_RDMCMP_STATUS_P_ERR_POST          (1U << 30)
#define DMAC_RDMCMP_STATUS_P_ERR_PRE           (1U << 16)
#define DMAC_RDMCMP_STATUS_E_PERI              (1U << 4)
#define DMAC_RDMCMP_STATUS_E_MEM               (1U << 3)
#define DMAC_RDMCMP_STATUS_E_BUS               (1U << 2)
#define DMAC_RDMCMP_STATUS_E_APB               (1U << 1)
#define DMAC_RDMCMP_STATUS_E_OTH               (1U << 0)

/* RDMRATE_RD */
#define DMAC_RDMRATE_RD_RATE_RD_ACCESS_CNT_EN  (1U << 31)
#define DMAC_RDMRATE_RD_RATE_RD_ACCESS_CNT     (0xFFU << 0)

/* RDMRATE_WR */
#define DMAC_RDMRATE_WR_RATE_WR_ACCESS_CNT_EN  (1U << 31)
#define DMAC_RDMRATE_WR_RATE_WR_ACCESS_CNT     (0xFFU << 0)

/* RDMSAR */
#define DMAC_RDMSAR_SAR_31_0                   (0xFFFFFFFFU << 0)

/* RDMDAR */
#define DMAC_RDMDAR_DAR_31_0                   (0xFFFFFFFFU << 0)

/* RDMTCR */
#define DMAC_RDMTCR_TCR_23_0                   (0xFFFFFFU << 0)

/* RDMCHCR */
#define DMAC_RDMCHCR_CAE                       (1U << 31)
#define DMAC_RDMCHCR_CAIE                      (1U << 30)
#define DMAC_RDMCHCR_DPM_1_0                   (0x3U << 28)
#define DMAC_RDMCHCR_RPT_3_0                   (0xFU << 24)
#define DMAC_RDMCHCR_WAIT                      (1U << 23)
#define DMAC_RDMCHCR_DPB                       (1U << 22)
#define DMAC_RDMCHCR_TS_3_2                    (0x3U << 20)
#define DMAC_RDMCHCR_DSE                       (1U << 19)
#define DMAC_RDMCHCR_DSIE                      (1U << 18)
#define DMAC_RDMCHCR_DM_1_0                    (0x3U << 14)
#define DMAC_RDMCHCR_SM_1_0                    (0x3U << 12)
#define DMAC_RDMCHCR_RS_3_0                    (0xFU << 8)
#define DMAC_RDMCHCR_TS_1_0                    (0x3U << 3)
#define DMAC_RDMCHCR_IE                        (1U << 2)
#define DMAC_RDMCHCR_TE                        (1U << 1)
#define DMAC_RDMCHCR_DE                        (1U << 0)

/* RDMFIXSAR */
#define DMAC_RDMFIXSAR_SAR_39_32               (0xFFU << 0)

/* RDMFIXDAR */
#define DMAC_RDMFIXDAR_DAR_39_32               (0xFFU << 0)

/* RDMTCRB */
#define DMAC_RDMTCRB_TCRB_23_0                 (0xFFFFFFU << 0)

/* RDMCHCRB */
#define DMAC_RDMCHCRB_DCNT_7_0                 (0xFFU << 24)
#define DMAC_RDMCHCRB_DPTR_7_0                 (0xFFU << 16)
#define DMAC_RDMCHCRB_DRST                     (1U << 15)
#define DMAC_RDMCHCRB_DREQOSEN                 (1U << 14)
#define DMAC_RDMCHCRB_DSIEEN                   (1U << 10)
#define DMAC_RDMCHCRB_DTS                      (1U << 8)
#define DMAC_RDMCHCRB_SLM_3_0                  (0xFU << 4)
#define DMAC_RDMCHCRB_PRI_3_0                  (0xFU << 0)

/* RDMTSR */
#define DMAC_RDMTSR_TSR_31_0                   (0xFFFFFFFFU << 0)

/* RDMTSRB */
#define DMAC_RDMTSRB_TSR_31_0                  (0xFFFFFFFFU << 0)

/* RDMRS */
#define DMAC_RDMRS_MID_5_0                     (0x3FU << 2)
#define DMAC_RDMRS_RID_1_0                     (0x3U << 0)

/* RDMBUFCR */
#define DMAC_RDMBUFCR_MBU_8_0                  (0x1FFU << 16)
#define DMAC_RDMBUFCR_ULB_10_0                 (0x7FFU << 0)

/* RDMDPBASE */
#define DMAC_RDMDPBASE_DPBASE_31_4             (0xFFFFFFFU << 4)
#define DMAC_RDMDPBASE_SEL                     (1U << 0)

/* RDMDPCR */
#define DMAC_RDMDPCR_DIPT_7_0                  (0xFFU << 24)
#define DMAC_RDMDPCR_DIPT_11_8                 (0xFU << 16)
#define DMAC_RDMDPCR_DCNT_11_8                 (0xFU << 8)
#define DMAC_RDMDPCR_DPTR_11_8                 (0xFU << 0)

/* RDMDPEVTCR */
#define DMAC_RDMDPEVTCR_RST                    (1U << 7)
#define DMAC_RDMDPEVTCR_EXEN                   (1U << 6)
#define DMAC_RDMDPEVTCR_EVTID_4_0              (0x1FU << 0)

/* RDMDPEVTCNT */
#define DMAC_RDMDPEVTCNT_OV                    (1U << 7)
#define DMAC_RDMDPEVTCNT_EVTCNT_6_0            (0x7FU << 0)

/* RDMFIXDPBASE */
#define DMAC_RDMFIXDPBASE_DPBASE_39_32         (0xFFU << 0)

/* RDMDREQOS */
#define DMAC_RDMDREQOS_DREQOS_7_0              (0xFFU << 0)

/* RDMREGIONID */
#define DMAC_RDMREGIONID_REGIONID              (0xFU << 0)

/* RDMCHID */
#define DMAC_RDMCHID_CHID                      (0xFU << 0)

/* RDMSEC */
#define DMAC_RDMSEC_S                          (1U << 0)

/* RDMCHCLR */
#define DMAC_RDMCHCLR_CLR                      (1U << 0)

/* RDMISTA */
#define DMAC_RDMISTA_OV                        (1U << 16)
#define DMAC_RDMISTA_I                         (1U << 0)

/* RDMADR40MODE */
#define DMAC_RDMADR40MODE_ADR40                (1U << 0)


/* SYS-DMAC register bit definitions (shift/mask per field) */
/* SDMOR */
#define DMAC_SDMOR_PR_1_0                      (0x3U << 8)
#define DMAC_SDMOR_AE                          (1U << 2)
#define DMAC_SDMOR_DME                         (1U << 0)

/* SDMERRDET */
#define DMAC_SDMERRDET_ERROR_DETECT            (1U << 0)

/* SDMERRADR */
#define DMAC_SDMERRADR_ERROR_ADDR_31_0         (0xFFFFFFFFU << 0)

/* SDMERRPID */
#define DMAC_SDMERRPID_ERROR_PID_31_0          (0xFFFFFFFFU << 0)

/* SDMAPBEDC */
#define DMAC_SDMAPBEDC_PWDATA_PUBLIC_ERR       (1U << 19)
#define DMAC_SDMAPBEDC_PADDR_PUBLIC_ERR        (1U << 18)
#define DMAC_SDMAPBEDC_PWDATA_CH_ERR           (1U << 17)
#define DMAC_SDMAPBEDC_PADDR_CH_ERR            (1U << 16)
#define DMAC_SDMAPBEDC_P_APBPUBLIC_ERR         (1U << 1)
#define DMAC_SDMAPBEDC_P_APBCH_ERR             (1U << 0)

/* SDMAPB_CH_PADDR */
#define DMAC_SDMAPB_CH_PADDR_PADDR_31_0        (0xFFFFFFFFU << 0)

/* SDMAPB_CH_PWDATA */
#define DMAC_SDMAPB_CH_PWDATA_PWDATA_31_0      (0xFFFFFFFFU << 0)

/* SDMAPB_PUBLIC_PADDR */
#define DMAC_SDMAPB_PUBLIC_PADDR_PADDR_31_0    (0xFFFFFFFFU << 0)

/* SDMAPB_PUBLIC_PWDATA */
#define DMAC_SDMAPB_PUBLIC_PWDATA_PWDATA_31_0  (0xFFFFFFFFU << 0)

/* SDMDMCMP_STATUS */
#define DMAC_SDMDMCMP_STATUS_EN                (1U << 31)
#define DMAC_SDMDMCMP_STATUS_P_ERR_POST        (1U << 30)
#define DMAC_SDMDMCMP_STATUS_P_ERR_PRE         (1U << 16)
#define DMAC_SDMDMCMP_STATUS_E_PERI            (1U << 4)
#define DMAC_SDMDMCMP_STATUS_E_MEM             (1U << 3)
#define DMAC_SDMDMCMP_STATUS_E_BUS             (1U << 2)
#define DMAC_SDMDMCMP_STATUS_E_APB             (1U << 1)
#define DMAC_SDMDMCMP_STATUS_E_OTH             (1U << 0)

/* SDMRATE_RD */
#define DMAC_SDMRATE_RD_RATE_RD_ACCESS_CNT_EN  (1U << 31)
#define DMAC_SDMRATE_RD_RATE_RD_ACCESS_CNT     (0xFFU << 0)

/* SDMRATE_WR */
#define DMAC_SDMRATE_WR_RATE_WR_ACCESS_CNT_EN  (1U << 31)
#define DMAC_SDMRATE_WR_RATE_WR_ACCESS_CNT     (0xFFU << 0)

/* SDMSAR */
#define DMAC_SDMSAR_SAR_31_0                   (0xFFFFFFFFU << 0)

/* SDMDAR */
#define DMAC_SDMDAR_DAR_31_0                   (0xFFFFFFFFU << 0)

/* SDMTCR */
#define DMAC_SDMTCR_TCR_23_0                   (0xFFFFFFU << 0)

/* SDMCHCR */
#define DMAC_SDMCHCR_CAE                       (1U << 31)
#define DMAC_SDMCHCR_CAIE                      (1U << 30)
#define DMAC_SDMCHCR_DPM_1_0                   (0x3U << 28)
#define DMAC_SDMCHCR_RPT_3_0                   (0xFU << 24)
#define DMAC_SDMCHCR_WAIT                      (1U << 23)
#define DMAC_SDMCHCR_DPB                       (1U << 22)
#define DMAC_SDMCHCR_TS_3_2                    (0x3U << 20)
#define DMAC_SDMCHCR_DSE                       (1U << 19)
#define DMAC_SDMCHCR_DSIE                      (1U << 18)
#define DMAC_SDMCHCR_DM_1_0                    (0x3U << 14)
#define DMAC_SDMCHCR_SM_1_0                    (0x3U << 12)
#define DMAC_SDMCHCR_RS_3_0                    (0xFU << 8)
#define DMAC_SDMCHCR_TS_1_0                    (0x3U << 3)
#define DMAC_SDMCHCR_IE                        (1U << 2)
#define DMAC_SDMCHCR_TE                        (1U << 1)
#define DMAC_SDMCHCR_DE                        (1U << 0)

/* SDMFIXSAR */
#define DMAC_SDMFIXSAR_SAR_39_32               (0xFFU << 0)

/* SDMFIXDAR */
#define DMAC_SDMFIXDAR_DAR_39_32               (0xFFU << 0)

/* SDMTCRB */
#define DMAC_SDMTCRB_TCRB_23_0                 (0xFFFFFFU << 0)

/* SDMCHCRB */
#define DMAC_SDMCHCRB_DCNT_7_0                 (0xFFU << 24)
#define DMAC_SDMCHCRB_DPTR_7_0                 (0xFFU << 16)
#define DMAC_SDMCHCRB_DRST                     (1U << 15)
#define DMAC_SDMCHCRB_DREQOSEN                 (1U << 14)
#define DMAC_SDMCHCRB_DSIEEN                   (1U << 10)
#define DMAC_SDMCHCRB_DTS                      (1U << 8)
#define DMAC_SDMCHCRB_SLM_3_0                  (0xFU << 4)
#define DMAC_SDMCHCRB_PRI_3_0                  (0xFU << 0)

/* SDMTSR */
#define DMAC_SDMTSR_TSR_31_0                   (0xFFFFFFFFU << 0)

/* SDMTSRB */
#define DMAC_SDMTSRB_TSR_31_0                  (0xFFFFFFFFU << 0)

/* SDMRS */
#define DMAC_SDMRS_MID_5_0                     (0x3FU << 2)
#define DMAC_SDMRS_RID_1_0                     (0x3U << 0)

/* SDMBUFCR */
#define DMAC_SDMBUFCR_MBU_8_0                  (0x1FFU << 16)
#define DMAC_SDMBUFCR_ULB_10_0                 (0x7FFU << 0)

/* SDMDPBASE */
#define DMAC_SDMDPBASE_DPBASE_31_4             (0xFFFFFFFU << 4)
#define DMAC_SDMDPBASE_SEL                     (1U << 0)

/* SDMDPCR */
#define DMAC_SDMDPCR_DIPT_7_0                  (0xFFU << 24)
#define DMAC_SDMDPCR_DIPT_11_8                 (0xFU << 16)
#define DMAC_SDMDPCR_DCNT_11_8                 (0xFU << 8)
#define DMAC_SDMDPCR_DPTR_11_8                 (0xFU << 0)

/* SDMDPEVTCR */
#define DMAC_SDMDPEVTCR_RST                    (1U << 7)
#define DMAC_SDMDPEVTCR_EXEN                   (1U << 6)
#define DMAC_SDMDPEVTCR_EVTID_4_0              (0x1FU << 0)

/* SDMDPEVTCNT */
#define DMAC_SDMDPEVTCNT_OV                    (1U << 7)
#define DMAC_SDMDPEVTCNT_EVTCNT_6_0            (0x7FU << 0)

/* SDMFIXDPBASE */
#define DMAC_SDMFIXDPBASE_DPBASE_39_32         (0xFFU << 0)

/* SDMDREQOS */
#define DMAC_SDMDREQOS_DREQOS_7_0              (0xFFU << 0)

/* SDMREGIONID */
#define DMAC_SDMREGIONID_REGIONID              (0xFU << 0)

/* SDMCHID */
#define DMAC_SDMCHID_CHID                      (0xFU << 0)

/* SDMSEC */
#define DMAC_SDMSEC_S                          (1U << 0)

/* SDMCHCLR */
#define DMAC_SDMCHCLR_CLR                      (1U << 0)

/* SDMISTA */
#define DMAC_SDMISTA_OV                        (1U << 16)
#define DMAC_SDMISTA_I                         (1U << 0)

/* SDMADR40MODE */
#define DMAC_SDMADR40MODE_ADR40                (1U << 0)
/* RT-DMAC register field value definitions (already shifted into position) */
#define DMAC_RDMOR_PR_1_0_FIXED                          (0U << 8)
#define DMAC_RDMOR_PR_1_0_ROUND_ROBIN                    (3U << 8)

#define DMAC_RDMOR_AE_NO_ERR                             (0U << 2)
#define DMAC_RDMOR_AE_ERR                                (1U << 2)

#define DMAC_RDMOR_DME_DISABLE                           (0U << 0)
#define DMAC_RDMOR_DME_ENABLE                            (1U << 0)

#define DMAC_RDMBUFMODE_BUFMODE_NORMAL                   (0U << 0)
#define DMAC_RDMBUFMODE_BUFMODE_PARTIAL                  (1U << 0)

#define DMAC_RDMERRDET_ERROR_DETECT_NO_ERR               (0U << 0)
#define DMAC_RDMERRDET_ERROR_DETECT_ERR                  (1U << 0)

#define DMAC_RDMAPBEDC_PWDATA_PUBLIC_ERR_NORMAL          (0U << 19)
#define DMAC_RDMAPBEDC_PWDATA_PUBLIC_ERR_ERROR           (1U << 19)

#define DMAC_RDMAPBEDC_PADDR_PUBLIC_ERR_NORMAL           (0U << 18)
#define DMAC_RDMAPBEDC_PADDR_PUBLIC_ERR_ERROR            (1U << 18)

#define DMAC_RDMAPBEDC_PWDATA_CH_ERR_NORMAL              (0U << 17)
#define DMAC_RDMAPBEDC_PWDATA_CH_ERR_ERROR               (1U << 17)

#define DMAC_RDMAPBEDC_PADDR_CH_ERR_NORMAL               (0U << 16)
#define DMAC_RDMAPBEDC_PADDR_CH_ERR_ERROR                (1U << 16)

#define DMAC_RDMAPBEDC_P_APBPUBLIC_ERR_NO_INJECT         (0U << 1)
#define DMAC_RDMAPBEDC_P_APBPUBLIC_ERR_INJECT            (1U << 1)

#define DMAC_RDMAPBEDC_P_APBCH_ERR_NO_INJECT             (0U << 0)
#define DMAC_RDMAPBEDC_P_APBCH_ERR_INJECT                (1U << 0)

#define DMAC_RDMCMP_STATUS_EN_DISABLE                    (0U << 31)
#define DMAC_RDMCMP_STATUS_EN_ENABLE                     (1U << 31)

#define DMAC_RDMCMP_STATUS_P_ERR_POST_DISABLE            (0U << 30)
#define DMAC_RDMCMP_STATUS_P_ERR_POST_ENABLE             (1U << 30)

#define DMAC_RDMCMP_STATUS_P_ERR_PRE_DISABLE             (0U << 16)
#define DMAC_RDMCMP_STATUS_P_ERR_PRE_ENABLE              (1U << 16)

#define DMAC_RDMRATE_RD_RATE_RD_ACCESS_CNT_EN_DISABLE    (0U << 31)
#define DMAC_RDMRATE_RD_RATE_RD_ACCESS_CNT_EN_ENABLE     (1U << 31)

#define DMAC_RDMRATE_WR_RATE_WR_ACCESS_CNT_EN_DISABLE    (0U << 31)
#define DMAC_RDMRATE_WR_RATE_WR_ACCESS_CNT_EN_ENABLE     (1U << 31)

#define DMAC_RDMCHCR_CAIE_DISABLE                        (0U << 30)
#define DMAC_RDMCHCR_CAIE_ENABLE                         (1U << 30)

#define DMAC_RDMCHCR_DPM_1_0_DISABLE                     (0U << 28)
#define DMAC_RDMCHCR_DPM_1_0_NORMAL                      (1U << 28)
#define DMAC_RDMCHCR_DPM_1_0_REPEAT                      (2U << 28)
#define DMAC_RDMCHCR_DPM_1_0_INFINITE_REPEAT             (3U << 28)

#define DMAC_RDMCHCR_WAIT_NORMAL                         (0U << 23)
#define DMAC_RDMCHCR_WAIT_SUSPEND                        (1U << 23)

#define DMAC_RDMCHCR_DPB_FROM_REGS                       (0U << 22)
#define DMAC_RDMCHCR_DPB_AFTER_DESC_READ                 (1U << 22)

#define DMAC_RDMCHCR_TS_3_2_0                            (0U << 20)
#define DMAC_RDMCHCR_TS_3_2_1                            (1U << 20)

#define DMAC_RDMCHCR_DSE_RUNNING                         (0U << 19)
#define DMAC_RDMCHCR_DSE_STEP_END                        (1U << 19)

#define DMAC_RDMCHCR_DSIE_DISABLE                        (0U << 18)
#define DMAC_RDMCHCR_DSIE_ENABLE                         (1U << 18)

#define DMAC_RDMCHCR_DM_1_0_FIXED                        (0U << 14)
#define DMAC_RDMCHCR_DM_1_0_INC                          (1U << 14)
#define DMAC_RDMCHCR_DM_1_0_DEC                          (2U << 14)

#define DMAC_RDMCHCR_SM_1_0_FIXED                        (0U << 12)
#define DMAC_RDMCHCR_SM_1_0_INC                          (1U << 12)
#define DMAC_RDMCHCR_SM_1_0_DEC                          (2U << 12)

#define DMAC_RDMCHCR_RS_3_0_AUTO_REQ                     (4U << 8)
#define DMAC_RDMCHCR_RS_3_0_EXT_RS                       (8U << 8)

#define DMAC_RDMCHCR_TS_1_0_0                            (0U << 3)
#define DMAC_RDMCHCR_TS_1_0_1                            (1U << 3)
#define DMAC_RDMCHCR_TS_1_0_2                            (2U << 3)
#define DMAC_RDMCHCR_TS_1_0_3                            (3U << 3)

#define DMAC_RDMCHCR_IE_DISABLE                          (0U << 2)
#define DMAC_RDMCHCR_IE_ENABLE                           (1U << 2)

#define DMAC_RDMCHCR_TE_NOT_END                          (0U << 1)
#define DMAC_RDMCHCR_TE_END                              (1U << 1)

#define DMAC_RDMCHCR_DE_DISABLE                          (0U << 0)
#define DMAC_RDMCHCR_DE_ENABLE                           (1U << 0)

#define DMAC_RDMCHCRB_DRST_NONE                          (0U << 15)
#define DMAC_RDMCHCRB_DRST_RESET                         (1U << 15)

#define DMAC_RDMCHCRB_DREQOSEN_DISABLE                   (0U << 14)
#define DMAC_RDMCHCRB_DREQOSEN_ENABLE                    (1U << 14)

#define DMAC_RDMCHCRB_DSIEEN_DISABLE                     (0U << 10)
#define DMAC_RDMCHCRB_DSIEEN_ENABLE                      (1U << 10)

#define DMAC_RDMCHCRB_DTS_CHCR_TS                        (0U << 8)
#define DMAC_RDMCHCRB_DTS_BYTE                           (1U << 8)

#define DMAC_RDMCHCRB_SLM_3_0_NORMAL                     (0U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_256                        (8U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_512                        (9U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_1024                       (10U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_2048                       (11U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_4096                       (12U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_8192                       (13U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_16384                      (14U << 4)
#define DMAC_RDMCHCRB_SLM_3_0_32768                      (15U << 4)

#define DMAC_RDMDPBASE_SEL_EXTERNAL_MEM                  (1U << 0)

#define DMAC_RDMDPEVTCR_RST_INIT                         (1U << 7)

#define DMAC_RDMDPEVTCR_EXEN_DISABLE                     (0U << 6)
#define DMAC_RDMDPEVTCR_EXEN_ENABLE                      (1U << 6)

#define DMAC_RDMDPEVTCNT_OV_NO_OVERFLOW                  (0U << 7)
#define DMAC_RDMDPEVTCNT_OV_OVERFLOW                     (1U << 7)

#define DMAC_RDMSEC_S_NONSECURE                          (0U << 0)
#define DMAC_RDMSEC_S_SECURE                             (1U << 0)

#define DMAC_RDMCHCLR_CLR_IGNORED                        (0U << 0)
#define DMAC_RDMCHCLR_CLR_CLEAR                          (1U << 0)

#define DMAC_RDMISTA_OV_NONE                             (0U << 16)
#define DMAC_RDMISTA_OV_EXIST                            (1U << 16)

#define DMAC_RDMISTA_I_NONE                              (0U << 0)
#define DMAC_RDMISTA_I_EXIST                             (1U << 0)

#define DMAC_RDMADR40MODE_ADR40_LEGACY_32                (0U << 0)
#define DMAC_RDMADR40MODE_ADR40_ADDR_40                  (1U << 0)


/* SYS-DMAC register field value definitions (already shifted into position) */
#define DMAC_SDMOR_PR_1_0_FIXED                          (0U << 8)
#define DMAC_SDMOR_PR_1_0_ROUND_ROBIN                    (3U << 8)

#define DMAC_SDMOR_AE_NO_ERR                             (0U << 2)
#define DMAC_SDMOR_AE_ERR                                (1U << 2)

#define DMAC_SDMOR_DME_DISABLE                           (0U << 0)
#define DMAC_SDMOR_DME_ENABLE                            (1U << 0)

#define DMAC_SDMERRDET_ERROR_DETECT_NO_ERR               (0U << 0)
#define DMAC_SDMERRDET_ERROR_DETECT_ERR                  (1U << 0)

#define DMAC_SDMAPBEDC_PWDATA_PUBLIC_ERR_NORMAL          (0U << 19)
#define DMAC_SDMAPBEDC_PWDATA_PUBLIC_ERR_ERROR           (1U << 19)

#define DMAC_SDMAPBEDC_PADDR_PUBLIC_ERR_NORMAL           (0U << 18)
#define DMAC_SDMAPBEDC_PADDR_PUBLIC_ERR_ERROR            (1U << 18)

#define DMAC_SDMAPBEDC_PWDATA_CH_ERR_NORMAL              (0U << 17)
#define DMAC_SDMAPBEDC_PWDATA_CH_ERR_ERROR               (1U << 17)

#define DMAC_SDMAPBEDC_PADDR_CH_ERR_NORMAL               (0U << 16)
#define DMAC_SDMAPBEDC_PADDR_CH_ERR_ERROR                (1U << 16)

#define DMAC_SDMAPBEDC_P_APBPUBLIC_ERR_NO_INJECT         (0U << 1)
#define DMAC_SDMAPBEDC_P_APBPUBLIC_ERR_INJECT            (1U << 1)

#define DMAC_SDMAPBEDC_P_APBCH_ERR_NO_INJECT             (0U << 0)
#define DMAC_SDMAPBEDC_P_APBCH_ERR_INJECT                (1U << 0)

#define DMAC_SDMDMCMP_STATUS_EN_DISABLE                  (0U << 31)
#define DMAC_SDMDMCMP_STATUS_EN_ENABLE                   (1U << 31)

#define DMAC_SDMDMCMP_STATUS_P_ERR_POST_DISABLE          (0U << 30)
#define DMAC_SDMDMCMP_STATUS_P_ERR_POST_ENABLE           (1U << 30)

#define DMAC_SDMDMCMP_STATUS_P_ERR_PRE_DISABLE           (0U << 16)
#define DMAC_SDMDMCMP_STATUS_P_ERR_PRE_ENABLE            (1U << 16)

#define DMAC_SDMRATE_RD_RATE_RD_ACCESS_CNT_EN_DISABLE    (0U << 31)
#define DMAC_SDMRATE_RD_RATE_RD_ACCESS_CNT_EN_ENABLE     (1U << 31)

#define DMAC_SDMRATE_WR_RATE_WR_ACCESS_CNT_EN_DISABLE    (0U << 31)
#define DMAC_SDMRATE_WR_RATE_WR_ACCESS_CNT_EN_ENABLE     (1U << 31)

#define DMAC_SDMCHCR_CAIE_DISABLE                        (0U << 30)
#define DMAC_SDMCHCR_CAIE_ENABLE                         (1U << 30)

#define DMAC_SDMCHCR_DPM_1_0_DISABLE                     (0U << 28)
#define DMAC_SDMCHCR_DPM_1_0_NORMAL                      (1U << 28)
#define DMAC_SDMCHCR_DPM_1_0_REPEAT                      (2U << 28)
#define DMAC_SDMCHCR_DPM_1_0_INFINITE_REPEAT             (3U << 28)

#define DMAC_SDMCHCR_WAIT_NORMAL                         (0U << 23)
#define DMAC_SDMCHCR_WAIT_SUSPEND                        (1U << 23)

#define DMAC_SDMCHCR_DPB_FROM_REGS                       (0U << 22)
#define DMAC_SDMCHCR_DPB_AFTER_DESC_READ                 (1U << 22)

#define DMAC_SDMCHCR_TS_3_2_0                            (0U << 20)
#define DMAC_SDMCHCR_TS_3_2_1                            (1U << 20)

#define DMAC_SDMCHCR_DSE_RUNNING                         (0U << 19)
#define DMAC_SDMCHCR_DSE_STEP_END                        (1U << 19)

#define DMAC_SDMCHCR_DSIE_DISABLE                        (0U << 18)
#define DMAC_SDMCHCR_DSIE_ENABLE                         (1U << 18)

#define DMAC_SDMCHCR_DM_1_0_FIXED                        (0U << 14)
#define DMAC_SDMCHCR_DM_1_0_INC                          (1U << 14)
#define DMAC_SDMCHCR_DM_1_0_DEC                          (2U << 14)

#define DMAC_SDMCHCR_SM_1_0_FIXED                        (0U << 12)
#define DMAC_SDMCHCR_SM_1_0_INC                          (1U << 12)
#define DMAC_SDMCHCR_SM_1_0_DEC                          (2U << 12)

#define DMAC_SDMCHCR_RS_3_0_AUTO_REQ                     (4U << 8)
#define DMAC_SDMCHCR_RS_3_0_EXT_RS                       (8U << 8)

#define DMAC_SDMCHCR_TS_1_0_0                            (0U << 3)
#define DMAC_SDMCHCR_TS_1_0_1                            (1U << 3)
#define DMAC_SDMCHCR_TS_1_0_2                            (2U << 3)
#define DMAC_SDMCHCR_TS_1_0_3                            (3U << 3)

#define DMAC_SDMCHCR_IE_DISABLE                          (0U << 2)
#define DMAC_SDMCHCR_IE_ENABLE                           (1U << 2)

#define DMAC_SDMCHCR_TE_NOT_END                          (0U << 1)
#define DMAC_SDMCHCR_TE_END                              (1U << 1)

#define DMAC_SDMCHCR_DE_DISABLE                          (0U << 0)
#define DMAC_SDMCHCR_DE_ENABLE                           (1U << 0)

#define DMAC_SDMCHCRB_DRST_NONE                          (0U << 15)
#define DMAC_SDMCHCRB_DRST_RESET                         (1U << 15)

#define DMAC_SDMCHCRB_DREQOSEN_DISABLE                   (0U << 14)
#define DMAC_SDMCHCRB_DREQOSEN_ENABLE                    (1U << 14)

#define DMAC_SDMCHCRB_DSIEEN_DISABLE                     (0U << 10)
#define DMAC_SDMCHCRB_DSIEEN_ENABLE                      (1U << 10)

#define DMAC_SDMCHCRB_DTS_CHCR_TS                        (0U << 8)
#define DMAC_SDMCHCRB_DTS_BYTE                           (1U << 8)

#define DMAC_SDMCHCRB_SLM_3_0_NORMAL                     (0U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_256                        (8U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_512                        (9U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_1024                       (10U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_2048                       (11U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_4096                       (12U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_8192                       (13U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_16384                      (14U << 4)
#define DMAC_SDMCHCRB_SLM_3_0_32768                      (15U << 4)

#define DMAC_SDMDPBASE_SEL_EXTERNAL_MEM                  (1U << 0)

#define DMAC_SDMDPEVTCR_RST_INIT                         (1U << 7)

#define DMAC_SDMDPEVTCR_EXEN_DISABLE                     (0U << 6)
#define DMAC_SDMDPEVTCR_EXEN_ENABLE                      (1U << 6)

#define DMAC_SDMDPEVTCNT_OV_NO_OVERFLOW                  (0U << 7)
#define DMAC_SDMDPEVTCNT_OV_OVERFLOW                     (1U << 7)

#define DMAC_SDMSEC_S_NONSECURE                          (0U << 0)
#define DMAC_SDMSEC_S_SECURE                             (1U << 0)

#define DMAC_SDMCHCLR_CLR_IGNORED                        (0U << 0)
#define DMAC_SDMCHCLR_CLR_CLEAR                          (1U << 0)

#define DMAC_SDMISTA_OV_NONE                             (0U << 16)
#define DMAC_SDMISTA_OV_EXIST                            (1U << 16)

#define DMAC_SDMISTA_I_NONE                              (0U << 0)
#define DMAC_SDMISTA_I_EXIST                             (1U << 0)

#define DMAC_SDMADR40MODE_ADR40_LEGACY_32                (0U << 0)
#define DMAC_SDMADR40MODE_ADR40_ADDR_40                  (1U << 0)




/* =========================================================================
 * RT-DMAC - DMA Request Source (DMARS)
 * ========================================================================= */

/* WCRC0 */
#define DMAC_RT_REQ_WCRC0_TSIP0_RES     0x10U
#define DMAC_RT_REQ_WCRC0_TSIP0_IN      0x11U
#define DMAC_RT_REQ_WCRC0_TSIP0_OUT     0x12U

#define DMAC_RT_REQ_WCRC0_TSIP1_RES     0x14U
#define DMAC_RT_REQ_WCRC0_TSIP1_IN      0x15U
#define DMAC_RT_REQ_WCRC0_TSIP1_OUT     0x16U

#define DMAC_RT_REQ_WCRC0_CRC0_RES      0x18U
#define DMAC_RT_REQ_WCRC0_CRC0_IN       0x19U
#define DMAC_RT_REQ_WCRC0_CRC0_OUT      0x1AU
#define DMAC_RT_REQ_WCRC0_CRC0_BIDIR    0x1BU

#define DMAC_RT_REQ_WCRC0_KCRC4_RES     0x1CU
#define DMAC_RT_REQ_WCRC0_KCRC4_IN      0x1DU
#define DMAC_RT_REQ_WCRC0_KCRC4_OUT     0x1EU
#define DMAC_RT_REQ_WCRC0_KCRC4_BIDIR   0x1FU


/* WCRC1 */
#define DMAC_RT_REQ_WCRC1_TSIP2_RES     0x40U
#define DMAC_RT_REQ_WCRC1_TSIP2_IN      0x41U
#define DMAC_RT_REQ_WCRC1_TSIP2_OUT     0x42U

#define DMAC_RT_REQ_WCRC1_TSIP3_RES     0x44U
#define DMAC_RT_REQ_WCRC1_TSIP3_IN      0x45U
#define DMAC_RT_REQ_WCRC1_TSIP3_OUT     0x46U

#define DMAC_RT_REQ_WCRC1_CRC1_RES      0x48U
#define DMAC_RT_REQ_WCRC1_CRC1_IN       0x49U
#define DMAC_RT_REQ_WCRC1_CRC1_OUT      0x4AU
#define DMAC_RT_REQ_WCRC1_CRC1_BIDIR    0x4BU

#define DMAC_RT_REQ_WCRC1_KCRC5_RES     0x4CU
#define DMAC_RT_REQ_WCRC1_KCRC5_IN      0x4DU
#define DMAC_RT_REQ_WCRC1_KCRC5_OUT     0x4EU
#define DMAC_RT_REQ_WCRC1_KCRC5_BIDIR   0x4FU


/* WCRC2 */
#define DMAC_RT_REQ_WCRC2_TSIP4_RES     0x80U
#define DMAC_RT_REQ_WCRC2_TSIP4_IN      0x81U
#define DMAC_RT_REQ_WCRC2_TSIP4_OUT     0x82U

#define DMAC_RT_REQ_WCRC2_TSIP5_RES     0x84U
#define DMAC_RT_REQ_WCRC2_TSIP5_IN      0x85U
#define DMAC_RT_REQ_WCRC2_TSIP5_OUT     0x86U

#define DMAC_RT_REQ_WCRC2_CRC2_RES      0x88U
#define DMAC_RT_REQ_WCRC2_CRC2_IN       0x89U
#define DMAC_RT_REQ_WCRC2_CRC2_OUT      0x8AU
#define DMAC_RT_REQ_WCRC2_CRC2_BIDIR    0x8BU

#define DMAC_RT_REQ_WCRC2_KCRC6_RES     0x8CU
#define DMAC_RT_REQ_WCRC2_KCRC6_IN      0x8DU
#define DMAC_RT_REQ_WCRC2_KCRC6_OUT     0x8EU
#define DMAC_RT_REQ_WCRC2_KCRC6_BIDIR   0x8FU


/* WCRC3 */
#define DMAC_RT_REQ_WCRC3_TSIP6_RES     0xC0U
#define DMAC_RT_REQ_WCRC3_TSIP6_IN      0xC1U
#define DMAC_RT_REQ_WCRC3_TSIP6_OUT     0xC2U

#define DMAC_RT_REQ_WCRC3_TSIP7_RES     0xC4U
#define DMAC_RT_REQ_WCRC3_TSIP7_IN      0xC5U
#define DMAC_RT_REQ_WCRC3_TSIP7_OUT     0xC6U

#define DMAC_RT_REQ_WCRC3_CRC3_RES      0xC8U
#define DMAC_RT_REQ_WCRC3_CRC3_IN       0xC9U
#define DMAC_RT_REQ_WCRC3_CRC3_OUT      0xCAU
#define DMAC_RT_REQ_WCRC3_CRC3_BIDIR    0xCBU

#define DMAC_RT_REQ_WCRC3_KCRC7_RES     0xCCU
#define DMAC_RT_REQ_WCRC3_KCRC7_IN      0xCDU
#define DMAC_RT_REQ_WCRC3_KCRC7_OUT     0xCEU
#define DMAC_RT_REQ_WCRC3_KCRC7_BIDIR   0xCFU


/* =========================================================================
 * SYS-DMAC - DMA Request Source (DMARS)
 * ========================================================================= */

/* TPU0 */
#define DMAC_SYS_REQ_TPU0_TX             0x17U

/* HSCIF */
#define DMAC_SYS_REQ_HSCIF0_RX           0x30U
#define DMAC_SYS_REQ_HSCIF0_TX           0x31U

#define DMAC_SYS_REQ_HSCIF1_RX           0x32U
#define DMAC_SYS_REQ_HSCIF1_TX           0x33U

#define DMAC_SYS_REQ_HSCIF2_RX           0x34U
#define DMAC_SYS_REQ_HSCIF2_TX           0x35U

#define DMAC_SYS_REQ_HSCIF3_RX           0x36U
#define DMAC_SYS_REQ_HSCIF3_TX           0x37U


/* MSIOF */
#define DMAC_SYS_REQ_MSIOF0_RX           0x40U
#define DMAC_SYS_REQ_MSIOF0_TX           0x41U

#define DMAC_SYS_REQ_MSIOF1_RX           0x42U
#define DMAC_SYS_REQ_MSIOF1_TX           0x43U

#define DMAC_SYS_REQ_MSIOF2_RX           0x44U
#define DMAC_SYS_REQ_MSIOF2_TX           0x45U

#define DMAC_SYS_REQ_MSIOF3_RX           0x46U
#define DMAC_SYS_REQ_MSIOF3_TX           0x47U

#define DMAC_SYS_REQ_MSIOF4_RX           0x48U
#define DMAC_SYS_REQ_MSIOF4_TX           0x49U

#define DMAC_SYS_REQ_MSIOF5_RX           0x4AU
#define DMAC_SYS_REQ_MSIOF5_TX           0x4BU


/* SCIF */
#define DMAC_SYS_REQ_SCIF0_RX            0x50U
#define DMAC_SYS_REQ_SCIF0_TX            0x51U

#define DMAC_SYS_REQ_SCIF1_RX            0x52U
#define DMAC_SYS_REQ_SCIF1_TX            0x53U

#define DMAC_SYS_REQ_SCIF3_RX            0x56U
#define DMAC_SYS_REQ_SCIF3_TX            0x57U

#define DMAC_SYS_REQ_SCIF4_RX            0x58U
#define DMAC_SYS_REQ_SCIF4_TX            0x59U


/* CAN-FD */
#define DMAC_SYS_REQ_CANFD_CF0_RX        0x70U
#define DMAC_SYS_REQ_CANFD_CF1_RX        0x72U
#define DMAC_SYS_REQ_CANFD_CF2_RX        0x74U
#define DMAC_SYS_REQ_CANFD_CF3_RX        0x76U
#define DMAC_SYS_REQ_CANFD_CF4_RX        0x78U
#define DMAC_SYS_REQ_CANFD_CF5_RX        0x7AU
#define DMAC_SYS_REQ_CANFD_CF6_RX        0x7CU
#define DMAC_SYS_REQ_CANFD_CF7_RX        0x7EU

#define DMAC_SYS_REQ_CANFD_RF0_RX        0x80U
#define DMAC_SYS_REQ_CANFD_RF1_RX        0x82U
#define DMAC_SYS_REQ_CANFD_RF2_RX        0x84U
#define DMAC_SYS_REQ_CANFD_RF3_RX        0x86U
#define DMAC_SYS_REQ_CANFD_RF4_RX        0x88U
#define DMAC_SYS_REQ_CANFD_RF5_RX        0x8AU
#define DMAC_SYS_REQ_CANFD_RF6_RX        0x8CU
#define DMAC_SYS_REQ_CANFD_RF7_RX        0x8EU


/* I2C0 */
#define DMAC_SYS_REQ_I2C0_MST_RX         0x90U
#define DMAC_SYS_REQ_I2C0_MST_TX         0x91U
#define DMAC_SYS_REQ_I2C0_SLV_RX         0xA0U
#define DMAC_SYS_REQ_I2C0_SLV_TX         0xA1U

/* I2C1 */
#define DMAC_SYS_REQ_I2C1_MST_RX         0x92U
#define DMAC_SYS_REQ_I2C1_MST_TX         0x93U
#define DMAC_SYS_REQ_I2C1_SLV_RX         0xA2U
#define DMAC_SYS_REQ_I2C1_SLV_TX         0xA3U

/* I2C2 */
#define DMAC_SYS_REQ_I2C2_MST_RX         0x94U
#define DMAC_SYS_REQ_I2C2_MST_TX         0x95U
#define DMAC_SYS_REQ_I2C2_SLV_RX         0xA4U
#define DMAC_SYS_REQ_I2C2_SLV_TX         0xA5U

/* I2C3 */
#define DMAC_SYS_REQ_I2C3_MST_RX         0x96U
#define DMAC_SYS_REQ_I2C3_MST_TX         0x97U
#define DMAC_SYS_REQ_I2C3_SLV_RX         0xA6U
#define DMAC_SYS_REQ_I2C3_SLV_TX         0xA7U

/* I2C4 */
#define DMAC_SYS_REQ_I2C4_MST_RX         0x98U
#define DMAC_SYS_REQ_I2C4_MST_TX         0x99U
#define DMAC_SYS_REQ_I2C4_SLV_RX         0xA8U
#define DMAC_SYS_REQ_I2C4_SLV_TX         0xA9U

/* I2C5 */
#define DMAC_SYS_REQ_I2C5_MST_RX         0x9AU
#define DMAC_SYS_REQ_I2C5_MST_TX         0x9BU
#define DMAC_SYS_REQ_I2C5_SLV_RX         0xAAU
#define DMAC_SYS_REQ_I2C5_SLV_TX         0xABU


/* =========================================================================
 * SYS-DMAC - SSI DMA Request Sources
 * ========================================================================= */

/* SSI SSID00 */
#define DMAC_SYS_REQ_SSI_SSID00_RX       0x6EU
#define DMAC_SYS_REQ_SSI_SSID00_TX       0x6FU

/* SSI SSID01 */
#define DMAC_SYS_REQ_SSI_SSID01_RX       0x6CU
#define DMAC_SYS_REQ_SSI_SSID01_TX       0x6DU

/* SSI SSID02 */
#define DMAC_SYS_REQ_SSI_SSID02_RX       0x6AU
#define DMAC_SYS_REQ_SSI_SSID02_TX       0x6BU

/* SSI SSID03 */
#define DMAC_SYS_REQ_SSI_SSID03_RX       0x68U
#define DMAC_SYS_REQ_SSI_SSID03_TX       0x69U

/* SSI SSID04 */
#define DMAC_SYS_REQ_SSI_SSID04_RX       0x66U
#define DMAC_SYS_REQ_SSI_SSID04_TX       0x67U

/* SSI SSID05 */
#define DMAC_SYS_REQ_SSI_SSID05_RX       0x64U
#define DMAC_SYS_REQ_SSI_SSID05_TX       0x65U

/* SSI SSID06 */
#define DMAC_SYS_REQ_SSI_SSID06_RX       0x62U
#define DMAC_SYS_REQ_SSI_SSID06_TX       0x63U

/* SSI SSID07 */
#define DMAC_SYS_REQ_SSI_SSID07_RX       0x60U
#define DMAC_SYS_REQ_SSI_SSID07_TX       0x61U

typedef enum
{
    /* RT-DMAC: WCRC0 */
    DMAC_REQUEST_WCRC0_TSIP0_RES = 0,
    DMAC_REQUEST_WCRC0_TSIP0_IN,
    DMAC_REQUEST_WCRC0_TSIP0_OUT,
    DMAC_REQUEST_WCRC0_TSIP1_RES,
    DMAC_REQUEST_WCRC0_TSIP1_IN,
    DMAC_REQUEST_WCRC0_TSIP1_OUT,
    DMAC_REQUEST_WCRC0_CRC0_RES,
    DMAC_REQUEST_WCRC0_CRC0_IN,
    DMAC_REQUEST_WCRC0_CRC0_OUT,
    DMAC_REQUEST_WCRC0_CRC0_BIDIR,
    DMAC_REQUEST_WCRC0_KCRC4_RES,
    DMAC_REQUEST_WCRC0_KCRC4_IN,
    DMAC_REQUEST_WCRC0_KCRC4_OUT,
    DMAC_REQUEST_WCRC0_KCRC4_BIDIR,

    /* RT-DMAC: WCRC1 */
    DMAC_REQUEST_WCRC1_TSIP2_RES,
    DMAC_REQUEST_WCRC1_TSIP2_IN,
    DMAC_REQUEST_WCRC1_TSIP2_OUT,
    DMAC_REQUEST_WCRC1_TSIP3_RES,
    DMAC_REQUEST_WCRC1_TSIP3_IN,
    DMAC_REQUEST_WCRC1_TSIP3_OUT,
    DMAC_REQUEST_WCRC1_CRC1_RES,
    DMAC_REQUEST_WCRC1_CRC1_IN,
    DMAC_REQUEST_WCRC1_CRC1_OUT,
    DMAC_REQUEST_WCRC1_CRC1_BIDIR,
    DMAC_REQUEST_WCRC1_KCRC5_RES,
    DMAC_REQUEST_WCRC1_KCRC5_IN,
    DMAC_REQUEST_WCRC1_KCRC5_OUT,
    DMAC_REQUEST_WCRC1_KCRC5_BIDIR,

    /* RT-DMAC: WCRC2 */
    DMAC_REQUEST_WCRC2_TSIP4_RES,
    DMAC_REQUEST_WCRC2_TSIP4_IN,
    DMAC_REQUEST_WCRC2_TSIP4_OUT,
    DMAC_REQUEST_WCRC2_TSIP5_RES,
    DMAC_REQUEST_WCRC2_TSIP5_IN,
    DMAC_REQUEST_WCRC2_TSIP5_OUT,
    DMAC_REQUEST_WCRC2_CRC2_RES,
    DMAC_REQUEST_WCRC2_CRC2_IN,
    DMAC_REQUEST_WCRC2_CRC2_OUT,
    DMAC_REQUEST_WCRC2_CRC2_BIDIR,
    DMAC_REQUEST_WCRC2_KCRC6_RES,
    DMAC_REQUEST_WCRC2_KCRC6_IN,
    DMAC_REQUEST_WCRC2_KCRC6_OUT,
    DMAC_REQUEST_WCRC2_KCRC6_BIDIR,

    /* RT-DMAC: WCRC3 */
    DMAC_REQUEST_WCRC3_TSIP6_RES,
    DMAC_REQUEST_WCRC3_TSIP6_IN,
    DMAC_REQUEST_WCRC3_TSIP6_OUT,
    DMAC_REQUEST_WCRC3_TSIP7_RES,
    DMAC_REQUEST_WCRC3_TSIP7_IN,
    DMAC_REQUEST_WCRC3_TSIP7_OUT,
    DMAC_REQUEST_WCRC3_CRC3_RES,
    DMAC_REQUEST_WCRC3_CRC3_IN,
    DMAC_REQUEST_WCRC3_CRC3_OUT,
    DMAC_REQUEST_WCRC3_CRC3_BIDIR,
    DMAC_REQUEST_WCRC3_KCRC7_RES,
    DMAC_REQUEST_WCRC3_KCRC7_IN,
    DMAC_REQUEST_WCRC3_KCRC7_OUT,
    DMAC_REQUEST_WCRC3_KCRC7_BIDIR,

    /* SYS-DMAC: TPU */
    DMAC_REQUEST_TPU0_TX,

    /* SYS-DMAC: HSCIF */
    DMAC_REQUEST_HSCIF0_RX,
    DMAC_REQUEST_HSCIF0_TX,
    DMAC_REQUEST_HSCIF1_RX,
    DMAC_REQUEST_HSCIF1_TX,
    DMAC_REQUEST_HSCIF2_RX,
    DMAC_REQUEST_HSCIF2_TX,
    DMAC_REQUEST_HSCIF3_RX,
    DMAC_REQUEST_HSCIF3_TX,

    /* SYS-DMAC: MSIOF */
    DMAC_REQUEST_MSIOF0_RX,
    DMAC_REQUEST_MSIOF0_TX,
    DMAC_REQUEST_MSIOF1_RX,
    DMAC_REQUEST_MSIOF1_TX,
    DMAC_REQUEST_MSIOF2_RX,
    DMAC_REQUEST_MSIOF2_TX,
    DMAC_REQUEST_MSIOF3_RX,
    DMAC_REQUEST_MSIOF3_TX,
    DMAC_REQUEST_MSIOF4_RX,
    DMAC_REQUEST_MSIOF4_TX,
    DMAC_REQUEST_MSIOF5_RX,
    DMAC_REQUEST_MSIOF5_TX,

    /* SYS-DMAC: SCIF */
    DMAC_REQUEST_SCIF0_RX,
    DMAC_REQUEST_SCIF0_TX,
    DMAC_REQUEST_SCIF1_RX,
    DMAC_REQUEST_SCIF1_TX,
    DMAC_REQUEST_SCIF3_RX,
    DMAC_REQUEST_SCIF3_TX,
    DMAC_REQUEST_SCIF4_RX,
    DMAC_REQUEST_SCIF4_TX,

    /* SYS-DMAC: SSI */
    DMAC_REQUEST_SSI_SSID00_RX,
    DMAC_REQUEST_SSI_SSID00_TX,
    DMAC_REQUEST_SSI_SSID01_RX,
    DMAC_REQUEST_SSI_SSID01_TX,
    DMAC_REQUEST_SSI_SSID02_RX,
    DMAC_REQUEST_SSI_SSID02_TX,
    DMAC_REQUEST_SSI_SSID03_RX,
    DMAC_REQUEST_SSI_SSID03_TX,
    DMAC_REQUEST_SSI_SSID04_RX,
    DMAC_REQUEST_SSI_SSID04_TX,
    DMAC_REQUEST_SSI_SSID05_RX,
    DMAC_REQUEST_SSI_SSID05_TX,
    DMAC_REQUEST_SSI_SSID06_RX,
    DMAC_REQUEST_SSI_SSID06_TX,
    DMAC_REQUEST_SSI_SSID07_RX,
    DMAC_REQUEST_SSI_SSID07_TX,

    /* SYS-DMAC: CAN-FD */
    DMAC_REQUEST_CANFD_CF0_RX,
    DMAC_REQUEST_CANFD_CF1_RX,
    DMAC_REQUEST_CANFD_CF2_RX,
    DMAC_REQUEST_CANFD_CF3_RX,
    DMAC_REQUEST_CANFD_CF4_RX,
    DMAC_REQUEST_CANFD_CF5_RX,
    DMAC_REQUEST_CANFD_CF6_RX,
    DMAC_REQUEST_CANFD_CF7_RX,
    DMAC_REQUEST_CANFD_RF0_RX,
    DMAC_REQUEST_CANFD_RF1_RX,
    DMAC_REQUEST_CANFD_RF2_RX,
    DMAC_REQUEST_CANFD_RF3_RX,
    DMAC_REQUEST_CANFD_RF4_RX,
    DMAC_REQUEST_CANFD_RF5_RX,
    DMAC_REQUEST_CANFD_RF6_RX,
    DMAC_REQUEST_CANFD_RF7_RX,

    /* SYS-DMAC: I2C master */
    DMAC_REQUEST_I2C0_MST_RX,
    DMAC_REQUEST_I2C0_MST_TX,
    DMAC_REQUEST_I2C1_MST_RX,
    DMAC_REQUEST_I2C1_MST_TX,
    DMAC_REQUEST_I2C2_MST_RX,
    DMAC_REQUEST_I2C2_MST_TX,
    DMAC_REQUEST_I2C3_MST_RX,
    DMAC_REQUEST_I2C3_MST_TX,
    DMAC_REQUEST_I2C4_MST_RX,
    DMAC_REQUEST_I2C4_MST_TX,
    DMAC_REQUEST_I2C5_MST_RX,
    DMAC_REQUEST_I2C5_MST_TX,

    /* SYS-DMAC: I2C slave */
    DMAC_REQUEST_I2C0_SLV_RX,
    DMAC_REQUEST_I2C0_SLV_TX,
    DMAC_REQUEST_I2C1_SLV_RX,
    DMAC_REQUEST_I2C1_SLV_TX,
    DMAC_REQUEST_I2C2_SLV_RX,
    DMAC_REQUEST_I2C2_SLV_TX,
    DMAC_REQUEST_I2C3_SLV_RX,
    DMAC_REQUEST_I2C3_SLV_TX,
    DMAC_REQUEST_I2C4_SLV_RX,
    DMAC_REQUEST_I2C4_SLV_TX,
    DMAC_REQUEST_I2C5_SLV_RX,
    DMAC_REQUEST_I2C5_SLV_TX,

    DMAC_REQUEST_MAX
} dmac_request_t;

/*
 * DMAC controller instances: 4 RT-DMAC (0 - 3) and 2 SYS-DMAC (0, 1).
 * SYS0 = base DMAC_SYS_DMAC1_BASE (module SYSDMAC1, interrupt group INTID_SYSDMA0_*),
 * SYS1 = base DMAC_SYS_DMAC2_BASE (module SYSDMAC2, interrupt group INTID_SYSDMA1_*).
 */
typedef enum
{
    DMAC_RT0 = 0U,
    DMAC_RT1,
    DMAC_RT2,
    DMAC_RT3,
    DMAC_SYS0,
    DMAC_SYS1,
    DMAC_INSTANCE_MAX
} dmac_instance_t;

typedef enum
{
    DMAC_CHANNEL_0 = 0U,
    DMAC_CHANNEL_1,
    DMAC_CHANNEL_2,
    DMAC_CHANNEL_3,
    DMAC_CHANNEL_4,
    DMAC_CHANNEL_5,
    DMAC_CHANNEL_6,
    DMAC_CHANNEL_7,
    DMAC_CHANNEL_8,
    DMAC_CHANNEL_9,
    DMAC_CHANNEL_10,
    DMAC_CHANNEL_11,
    DMAC_CHANNEL_12,
    DMAC_CHANNEL_13,
    DMAC_CHANNEL_14,
    DMAC_CHANNEL_15,
    DMAC_CHANNEL_MAX
} dmac_channel_t;

typedef struct
{
    dmac_instance_t instance;
    dmac_channel_t  channel;
} dmac_id_t;

static const uintptr_t g_dmac_base[DMAC_INSTANCE_MAX] =
{
    [DMAC_RT0]  = DMAC_RT_DMAC0_BASE,
    [DMAC_RT1]  = DMAC_RT_DMAC1_BASE,
    [DMAC_RT2]  = DMAC_RT_DMAC2_BASE,
    [DMAC_RT3]  = DMAC_RT_DMAC3_BASE,
    [DMAC_SYS0] = DMAC_SYS_DMAC1_BASE,
    [DMAC_SYS1] = DMAC_SYS_DMAC2_BASE,
};

static const uintptr_t g_dmac_cp_base[DMAC_INSTANCE_MAX] =
{
    [DMAC_RT0]  = DMAC_RT_DMACP0_BASE,
    [DMAC_RT1]  = DMAC_RT_DMACP1_BASE,
    [DMAC_RT2]  = DMAC_RT_DMACP2_BASE,
    [DMAC_RT3]  = DMAC_RT_DMACP3_BASE,
    [DMAC_SYS0] = DMAC_SYS_DMACP1_BASE,
    [DMAC_SYS1] = DMAC_SYS_DMACP2_BASE,
};

/*
 * GIC interrupt ID of each DMAC channel. The interrupt ID table lists two SYS-DMAC
 * groups: group 0 is SYS-DMAC1 and group 1 is SYS-DMAC2.
 */
#define DMAC_INTID_ROW(g)                                            \
    { g##_CH0,  g##_CH1,  g##_CH2,  g##_CH3,  g##_CH4,  g##_CH5,    \
      g##_CH6,  g##_CH7,  g##_CH8,  g##_CH9,  g##_CH10, g##_CH11,   \
      g##_CH12, g##_CH13, g##_CH14, g##_CH15 }

static const uint16_t g_dmac_intid[DMAC_INSTANCE_MAX][DMAC_CHANNEL_MAX] =
{
    [DMAC_RT0]  = DMAC_INTID_ROW(INTID_RTDMA0),
    [DMAC_RT1]  = DMAC_INTID_ROW(INTID_RTDMA1),
    [DMAC_RT2]  = DMAC_INTID_ROW(INTID_RTDMA2),
    [DMAC_RT3]  = DMAC_INTID_ROW(INTID_RTDMA3),
    [DMAC_SYS0] = DMAC_INTID_ROW(INTID_SYSDMA0),
    [DMAC_SYS1] = DMAC_INTID_ROW(INTID_SYSDMA1),
};

typedef enum
{
    DMAC_CONTROLLER_RT = 0,
    DMAC_CONTROLLER_SYS
} dmac_controller_t;

typedef struct
{
    dmac_controller_t controller;
    uint16_t          dmars;
} dmac_request_info_t;

#define DMAC_RT_ENTRY(request_)  \
    { DMAC_CONTROLLER_RT,  (uint16_t)(request_) }

#define DMAC_SYS_ENTRY(request_) \
    { DMAC_CONTROLLER_SYS, (uint16_t)(request_) }


static const dmac_request_info_t
g_dmac_request_info[DMAC_REQUEST_MAX] =
{
    /* RT-DMAC: WCRC0 */
    [DMAC_REQUEST_WCRC0_TSIP0_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_TSIP0_RES),
    [DMAC_REQUEST_WCRC0_TSIP0_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_TSIP0_IN),
    [DMAC_REQUEST_WCRC0_TSIP0_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_TSIP0_OUT),
    [DMAC_REQUEST_WCRC0_TSIP1_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_TSIP1_RES),
    [DMAC_REQUEST_WCRC0_TSIP1_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_TSIP1_IN),
    [DMAC_REQUEST_WCRC0_TSIP1_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_TSIP1_OUT),
    [DMAC_REQUEST_WCRC0_CRC0_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_CRC0_RES),
    [DMAC_REQUEST_WCRC0_CRC0_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_CRC0_IN),
    [DMAC_REQUEST_WCRC0_CRC0_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_CRC0_OUT),
    [DMAC_REQUEST_WCRC0_CRC0_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_CRC0_BIDIR),
    [DMAC_REQUEST_WCRC0_KCRC4_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_KCRC4_RES),
    [DMAC_REQUEST_WCRC0_KCRC4_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_KCRC4_IN),
    [DMAC_REQUEST_WCRC0_KCRC4_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_KCRC4_OUT),
    [DMAC_REQUEST_WCRC0_KCRC4_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC0_KCRC4_BIDIR),

    /* RT-DMAC: WCRC1 */
    [DMAC_REQUEST_WCRC1_TSIP2_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_TSIP2_RES),
    [DMAC_REQUEST_WCRC1_TSIP2_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_TSIP2_IN),
    [DMAC_REQUEST_WCRC1_TSIP2_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_TSIP2_OUT),
    [DMAC_REQUEST_WCRC1_TSIP3_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_TSIP3_RES),
    [DMAC_REQUEST_WCRC1_TSIP3_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_TSIP3_IN),
    [DMAC_REQUEST_WCRC1_TSIP3_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_TSIP3_OUT),
    [DMAC_REQUEST_WCRC1_CRC1_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_CRC1_RES),
    [DMAC_REQUEST_WCRC1_CRC1_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_CRC1_IN),
    [DMAC_REQUEST_WCRC1_CRC1_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_CRC1_OUT),
    [DMAC_REQUEST_WCRC1_CRC1_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_CRC1_BIDIR),
    [DMAC_REQUEST_WCRC1_KCRC5_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_KCRC5_RES),
    [DMAC_REQUEST_WCRC1_KCRC5_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_KCRC5_IN),
    [DMAC_REQUEST_WCRC1_KCRC5_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_KCRC5_OUT),
    [DMAC_REQUEST_WCRC1_KCRC5_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC1_KCRC5_BIDIR),

    /* RT-DMAC: WCRC2 */
    [DMAC_REQUEST_WCRC2_TSIP4_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_TSIP4_RES),
    [DMAC_REQUEST_WCRC2_TSIP4_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_TSIP4_IN),
    [DMAC_REQUEST_WCRC2_TSIP4_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_TSIP4_OUT),
    [DMAC_REQUEST_WCRC2_TSIP5_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_TSIP5_RES),
    [DMAC_REQUEST_WCRC2_TSIP5_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_TSIP5_IN),
    [DMAC_REQUEST_WCRC2_TSIP5_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_TSIP5_OUT),
    [DMAC_REQUEST_WCRC2_CRC2_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_CRC2_RES),
    [DMAC_REQUEST_WCRC2_CRC2_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_CRC2_IN),
    [DMAC_REQUEST_WCRC2_CRC2_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_CRC2_OUT),
    [DMAC_REQUEST_WCRC2_CRC2_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_CRC2_BIDIR),
    [DMAC_REQUEST_WCRC2_KCRC6_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_KCRC6_RES),
    [DMAC_REQUEST_WCRC2_KCRC6_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_KCRC6_IN),
    [DMAC_REQUEST_WCRC2_KCRC6_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_KCRC6_OUT),
    [DMAC_REQUEST_WCRC2_KCRC6_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC2_KCRC6_BIDIR),

    /* RT-DMAC: WCRC3 */
    [DMAC_REQUEST_WCRC3_TSIP6_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_TSIP6_RES),
    [DMAC_REQUEST_WCRC3_TSIP6_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_TSIP6_IN),
    [DMAC_REQUEST_WCRC3_TSIP6_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_TSIP6_OUT),
    [DMAC_REQUEST_WCRC3_TSIP7_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_TSIP7_RES),
    [DMAC_REQUEST_WCRC3_TSIP7_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_TSIP7_IN),
    [DMAC_REQUEST_WCRC3_TSIP7_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_TSIP7_OUT),
    [DMAC_REQUEST_WCRC3_CRC3_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_CRC3_RES),
    [DMAC_REQUEST_WCRC3_CRC3_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_CRC3_IN),
    [DMAC_REQUEST_WCRC3_CRC3_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_CRC3_OUT),
    [DMAC_REQUEST_WCRC3_CRC3_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_CRC3_BIDIR),
    [DMAC_REQUEST_WCRC3_KCRC7_RES] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_KCRC7_RES),
    [DMAC_REQUEST_WCRC3_KCRC7_IN] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_KCRC7_IN),
    [DMAC_REQUEST_WCRC3_KCRC7_OUT] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_KCRC7_OUT),
    [DMAC_REQUEST_WCRC3_KCRC7_BIDIR] =
        DMAC_RT_ENTRY(DMAC_RT_REQ_WCRC3_KCRC7_BIDIR),

    /* SYS-DMAC: TPU */
    [DMAC_REQUEST_TPU0_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_TPU0_TX),

    /* SYS-DMAC: HSCIF */
    [DMAC_REQUEST_HSCIF0_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF0_RX),
    [DMAC_REQUEST_HSCIF0_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF0_TX),
    [DMAC_REQUEST_HSCIF1_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF1_RX),
    [DMAC_REQUEST_HSCIF1_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF1_TX),
    [DMAC_REQUEST_HSCIF2_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF2_RX),
    [DMAC_REQUEST_HSCIF2_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF2_TX),
    [DMAC_REQUEST_HSCIF3_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF3_RX),
    [DMAC_REQUEST_HSCIF3_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_HSCIF3_TX),

    /* SYS-DMAC: MSIOF */
    [DMAC_REQUEST_MSIOF0_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF0_RX),
    [DMAC_REQUEST_MSIOF0_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF0_TX),
    [DMAC_REQUEST_MSIOF1_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF1_RX),
    [DMAC_REQUEST_MSIOF1_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF1_TX),
    [DMAC_REQUEST_MSIOF2_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF2_RX),
    [DMAC_REQUEST_MSIOF2_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF2_TX),
    [DMAC_REQUEST_MSIOF3_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF3_RX),
    [DMAC_REQUEST_MSIOF3_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF3_TX),
    [DMAC_REQUEST_MSIOF4_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF4_RX),
    [DMAC_REQUEST_MSIOF4_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF4_TX),
    [DMAC_REQUEST_MSIOF5_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF5_RX),
    [DMAC_REQUEST_MSIOF5_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_MSIOF5_TX),

    /* SYS-DMAC: SCIF */
    [DMAC_REQUEST_SCIF0_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF0_RX),
    [DMAC_REQUEST_SCIF0_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF0_TX),
    [DMAC_REQUEST_SCIF1_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF1_RX),
    [DMAC_REQUEST_SCIF1_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF1_TX),
    [DMAC_REQUEST_SCIF3_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF3_RX),
    [DMAC_REQUEST_SCIF3_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF3_TX),
    [DMAC_REQUEST_SCIF4_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF4_RX),
    [DMAC_REQUEST_SCIF4_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SCIF4_TX),

    /* SYS-DMAC: SSI */
    [DMAC_REQUEST_SSI_SSID00_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID00_RX),
    [DMAC_REQUEST_SSI_SSID00_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID00_TX),
    [DMAC_REQUEST_SSI_SSID01_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID01_RX),
    [DMAC_REQUEST_SSI_SSID01_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID01_TX),
    [DMAC_REQUEST_SSI_SSID02_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID02_RX),
    [DMAC_REQUEST_SSI_SSID02_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID02_TX),
    [DMAC_REQUEST_SSI_SSID03_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID03_RX),
    [DMAC_REQUEST_SSI_SSID03_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID03_TX),
    [DMAC_REQUEST_SSI_SSID04_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID04_RX),
    [DMAC_REQUEST_SSI_SSID04_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID04_TX),
    [DMAC_REQUEST_SSI_SSID05_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID05_RX),
    [DMAC_REQUEST_SSI_SSID05_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID05_TX),
    [DMAC_REQUEST_SSI_SSID06_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID06_RX),
    [DMAC_REQUEST_SSI_SSID06_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID06_TX),
    [DMAC_REQUEST_SSI_SSID07_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID07_RX),
    [DMAC_REQUEST_SSI_SSID07_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_SSI_SSID07_TX),

    /* SYS-DMAC: CAN-FD */
    [DMAC_REQUEST_CANFD_CF0_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF0_RX),
    [DMAC_REQUEST_CANFD_CF1_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF1_RX),
    [DMAC_REQUEST_CANFD_CF2_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF2_RX),
    [DMAC_REQUEST_CANFD_CF3_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF3_RX),
    [DMAC_REQUEST_CANFD_CF4_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF4_RX),
    [DMAC_REQUEST_CANFD_CF5_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF5_RX),
    [DMAC_REQUEST_CANFD_CF6_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF6_RX),
    [DMAC_REQUEST_CANFD_CF7_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_CF7_RX),
    [DMAC_REQUEST_CANFD_RF0_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF0_RX),
    [DMAC_REQUEST_CANFD_RF1_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF1_RX),
    [DMAC_REQUEST_CANFD_RF2_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF2_RX),
    [DMAC_REQUEST_CANFD_RF3_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF3_RX),
    [DMAC_REQUEST_CANFD_RF4_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF4_RX),
    [DMAC_REQUEST_CANFD_RF5_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF5_RX),
    [DMAC_REQUEST_CANFD_RF6_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF6_RX),
    [DMAC_REQUEST_CANFD_RF7_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_CANFD_RF7_RX),

    /* SYS-DMAC: I2C master */
    [DMAC_REQUEST_I2C0_MST_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C0_MST_RX),
    [DMAC_REQUEST_I2C0_MST_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C0_MST_TX),
    [DMAC_REQUEST_I2C1_MST_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C1_MST_RX),
    [DMAC_REQUEST_I2C1_MST_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C1_MST_TX),
    [DMAC_REQUEST_I2C2_MST_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C2_MST_RX),
    [DMAC_REQUEST_I2C2_MST_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C2_MST_TX),
    [DMAC_REQUEST_I2C3_MST_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C3_MST_RX),
    [DMAC_REQUEST_I2C3_MST_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C3_MST_TX),
    [DMAC_REQUEST_I2C4_MST_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C4_MST_RX),
    [DMAC_REQUEST_I2C4_MST_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C4_MST_TX),
    [DMAC_REQUEST_I2C5_MST_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C5_MST_RX),
    [DMAC_REQUEST_I2C5_MST_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C5_MST_TX),

    /* SYS-DMAC: I2C slave */
    [DMAC_REQUEST_I2C0_SLV_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C0_SLV_RX),
    [DMAC_REQUEST_I2C0_SLV_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C0_SLV_TX),
    [DMAC_REQUEST_I2C1_SLV_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C1_SLV_RX),
    [DMAC_REQUEST_I2C1_SLV_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C1_SLV_TX),
    [DMAC_REQUEST_I2C2_SLV_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C2_SLV_RX),
    [DMAC_REQUEST_I2C2_SLV_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C2_SLV_TX),
    [DMAC_REQUEST_I2C3_SLV_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C3_SLV_RX),
    [DMAC_REQUEST_I2C3_SLV_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C3_SLV_TX),
    [DMAC_REQUEST_I2C4_SLV_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C4_SLV_RX),
    [DMAC_REQUEST_I2C4_SLV_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C4_SLV_TX),
    [DMAC_REQUEST_I2C5_SLV_RX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C5_SLV_RX),
    [DMAC_REQUEST_I2C5_SLV_TX] =
        DMAC_SYS_ENTRY(DMAC_SYS_REQ_I2C5_SLV_TX),
};

/******************************************************************************
 *                     Ethernet AVB (EtherCAT KickCAT) Configuration          *
 ******************************************************************************/
/* Ethernet AVB channel 0 base address on R-Car Gen4 (V4H) devices */
#define AVB0_BASE_ADDR                   0xE6800000UL

#endif // __ASSEMBLER__

#ifdef __cplusplus
}
#endif

#endif /* DEVICE_CFG_H */
