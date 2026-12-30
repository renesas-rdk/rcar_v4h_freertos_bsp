/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

/**
 * @defgroup PFC_COMMON_PRIVATE PFC COMMON PRIVATE
 * @{
 * @brief PFC COMMON PRIVATE platform.
 *
 */

#ifndef R_PFC_COMMON_H
#define R_PFC_COMMON_H

#ifdef __cplusplus
extern "C" {
#endif

#include "device_cfg.h"

/* Mask field for enum id: to store PFC information. */
#define FUNC_START_POS       0    /* 4 bit: peripheral id [0-15] */
#define PIN_START_POS        4    /* 5 bit: pin [0-31] */
#define GROUP_START_POS      9    /* 4 bit: group [0-15] */
#define REG_TYPE_POS         13   /* 3 bit: reg_pfc_t [0-7] */

/* IPmSRn of Gen4 PFC:
 *   m (RCAR_PFC_IPSR)  : select register IPmSRn                    [0-3]
 *   bank (RCAR_PFC_IPSR_BANK): select nibble slot in IPmSRn        [0-7]
 */
#define RCAR_PFC_IPSR_BANK_POS       16   /* 3 bit: bank            [0-7] */
#define RCAR_PFC_IPSR_POS            19   /* 3 bit: m               [0-3] */

/** 
 * @brief PFC pins enumeration.
 * 
 * Defines pin numbers within each PFC group.
 */
typedef enum e_rcar_pfc_pin
{
    RCAR_PFC_PIN_00 = 0x00,           ///< PFC Pin 00
    RCAR_PFC_PIN_01 = 0x01,           ///< PFC Pin 01
    RCAR_PFC_PIN_02 = 0x02,           ///< PFC Pin 02
    RCAR_PFC_PIN_03 = 0x03,           ///< PFC Pin 03
    RCAR_PFC_PIN_04 = 0x04,           ///< PFC Pin 04
    RCAR_PFC_PIN_05 = 0x05,           ///< PFC Pin 05
    RCAR_PFC_PIN_06 = 0x06,           ///< PFC Pin 06
    RCAR_PFC_PIN_07 = 0x07,           ///< PFC Pin 07
    RCAR_PFC_PIN_08 = 0x08,           ///< PFC Pin 08
    RCAR_PFC_PIN_09 = 0x09,           ///< PFC Pin 09
    RCAR_PFC_PIN_10 = 0x0A,           ///< PFC Pin 10
    RCAR_PFC_PIN_11 = 0x0B,           ///< PFC Pin 11
    RCAR_PFC_PIN_12 = 0x0C,           ///< PFC Pin 12
    RCAR_PFC_PIN_13 = 0x0D,           ///< PFC Pin 13
    RCAR_PFC_PIN_14 = 0x0E,           ///< PFC Pin 14
    RCAR_PFC_PIN_15 = 0x0F,           ///< PFC Pin 15
    RCAR_PFC_PIN_16 = 0x10,           ///< PFC Pin 16
    RCAR_PFC_PIN_17 = 0x11,           ///< PFC Pin 17
    RCAR_PFC_PIN_18 = 0x12,           ///< PFC Pin 18
    RCAR_PFC_PIN_19 = 0x13,           ///< PFC Pin 19
    RCAR_PFC_PIN_20 = 0x14,           ///< PFC Pin 20
    RCAR_PFC_PIN_21 = 0x15,           ///< PFC Pin 21
    RCAR_PFC_PIN_22 = 0x16,           ///< PFC Pin 22
    RCAR_PFC_PIN_23 = 0x17,           ///< PFC Pin 23
    RCAR_PFC_PIN_24 = 0x18,           ///< PFC Pin 24
    RCAR_PFC_PIN_25 = 0x19,           ///< PFC Pin 25
    RCAR_PFC_PIN_26 = 0x1A,           ///< PFC Pin 26
    RCAR_PFC_PIN_27 = 0x1B,           ///< PFC Pin 27
    RCAR_PFC_PIN_28 = 0x1C,           ///< PFC Pin 28
    RCAR_PFC_PIN_29 = 0x1D,           ///< PFC Pin 29
    RCAR_PFC_PIN_30 = 0x1E,           ///< PFC Pin 30
    RCAR_PFC_PIN_31 = 0x1F,           ///< PFC Pin 31
} rcar_pfc_pin_t;

/** 
 * @brief Pin function pull settings.
 * 
 * Specifies the pull resistor configuration for a pin.
 */
typedef enum e_rcar_pfc_functions
{
    RCAR_PFC_PULL_DOWN = 0,         ///< Pull down
    RCAR_PFC_PULL_UP,               ///< Pull up
    RCAR_PFC_NO_PULL                ///< No pull
} rcar_pfc_functions_t;

/** Pin function ids */
typedef enum e_rcar_pfc_func_id
{
    RCAR_PFC_FUNC_0 = 0,            ///< Function 0
    RCAR_PFC_FUNC_1,                ///< Function 1
    RCAR_PFC_FUNC_2,                ///< Function 2
    RCAR_PFC_FUNC_3,                ///< Function 3

    /* Sentinel */
    INVALID_RCAR_PFC_FUNC,
    /* Do not add anything below */
} rcar_pfc_func_id_t;

/* Register PFC ids */
typedef enum e_reg_pfc
{
    REG_ALTSEL = 0,
    REG_DRVCTRL,
    REG_TDSEL,
    REG_MODSEL,
    REG_PERIPHERAL,

    /* Sentinel */
    INVALID_REG,
    /* Do not add anything below */
} reg_pfc_t;

/* Register PFC ids */
typedef enum e_modsel_func
{
    MODSEL_TAUJ_OUTPUT  = 0,
    MODSEL_TAUJ_INPUT   = 1,
    MODSEL_GPIO_MODE    = 0,
    MODSEL_I2C_MODE     = 1,

    /* Sentinel */
    INVALID_MODSEL,
    /* Do not add anything below */
} modsel_func_t;

/** m in IPmSRn register */
typedef enum e_rcar_ipsr
{
    RCAR_PFC_IP0SRn = 0,
    RCAR_PFC_IP1SRn,
    RCAR_PFC_IP2SRn,
    RCAR_PFC_IP3SRn,

    /* Sentinel */
    INVALID_RCAR_PFC_IPmSRn,
    /* Do not add anything below */
} rcar_ipsr_t;

/** Nibble slot (4-bit) in IPmSRn register */
typedef enum e_rcar_ipsr_bank
{
    RCAR_PFC_IPSR_BANK_0 = 0,
    RCAR_PFC_IPSR_BANK_1,
    RCAR_PFC_IPSR_BANK_2,
    RCAR_PFC_IPSR_BANK_3,
    RCAR_PFC_IPSR_BANK_4,
    RCAR_PFC_IPSR_BANK_5,
    RCAR_PFC_IPSR_BANK_6,
    RCAR_PFC_IPSR_BANK_7,

    /* Sentinel */
    INVALID_RCAR_PFC_IPSR_BANK,
    /* Do not add anything below */
} rcar_ipsr_bank_t;

#define GEN_ID(reg_pfc_t, grp, pin, fid)   \
(((uint32_t)(reg_pfc_t)<<REG_TYPE_POS) + ((uint32_t)(grp)<<GROUP_START_POS) + ((uint32_t)(pin)<<PIN_START_POS) + ((uint32_t)(fid)<<FUNC_START_POS))

#define GEN_PER_ID(grp, pin, fid, ipsr_index, bank) \
(((uint32_t)REG_PERIPHERAL << REG_TYPE_POS) | \
 ((uint32_t)(grp) << GROUP_START_POS) | \
 ((uint32_t)(pin) << PIN_START_POS) | \
 ((uint32_t)(fid) << FUNC_START_POS) | \
 ((uint32_t)(bank) << RCAR_PFC_IPSR_BANK_POS) | \
 ((uint32_t)(ipsr_index) << RCAR_PFC_IPSR_POS))

/******************* Define pin functions *******************/
#define CREATE_GROUP(name, ...) \
static int name[] = {__VA_ARGS__, -1};

typedef struct {
    e_module_id_t module_id;
    int *group;
} st_driver_group_t;

#define ADD_GROUP(name)     name

#ifdef __cplusplus
}
#endif

#endif /* R_PFC_COMMON_H */
