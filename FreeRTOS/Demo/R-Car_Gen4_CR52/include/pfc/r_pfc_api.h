/*************************************************************************************************************
* Copyright (c) 2026 Renesas Electronics Corporation
*
* SPDX-License-Identifier: MIT
*************************************************************************************************************/

#ifndef R_PFC_API_H
#define R_PFC_API_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

#include "r_pfc_common.h"

/**
* @defgroup PFC_Module Pin Function Control Module
* @{
* @brief Functions to configure pin functions and pull-up/pull-down settings for hardware modules.
*
* This module provides pin configuration for PFC mode and pull resistor settings.
* It includes initialization of pin groups and setting pins to pull-up, pull-down, or no pull states.
*/

/**
 * @brief Sets pin function for HW IP.
 * 
 * @param module - HW IP's module config.
 * @return 0 if successful 
 */
int pfcInitModule(st_module_config_t module);

/**
 * @brief Sets pin function for all defined HW IP's modules config.
 * 
 * @param module_list - Pointer to HW IP's module config.
 * @return 0 if successful 
 */
int pfcInitModules(st_module_config_t* module_list);

/**
 * @brief Sets a pin's function to gpio mode.
 * 
 * @param grp - GPIO group, see @ref rcar_pfc_group_t
 * @param pin - GPIO pin, see @ref rcar_pfc_pin_t
 * @return 0 if successful
 */
int pfcSetGPIO(rcar_pfc_group_t grp, rcar_pfc_pin_t pin);

/**
 * @brief Sets a pin's function to pull-up.
 * 
 * @param grp - GPIO group, see @ref rcar_pfc_group_t
 * @param pin - GPIO pin, see @ref rcar_pfc_pin_t
 * @return 0 if successful 
 */
int pfcSetPullUp(rcar_pfc_group_t grp, rcar_pfc_pin_t pin);

/**
 * @brief Sets a pin's function to pull-down.
 * 
 * @param grp - GPIO group, see @ref rcar_pfc_group_t
 * @param pin - GPIO pin, see @ref rcar_pfc_pin_t
 * @return 0 if successful 
 */
int pfcSetPullDown(rcar_pfc_group_t grp, rcar_pfc_pin_t pin);

/**
 * @brief Sets a pin's function to no pull.
 * 
 * @param grp - GPIO group, see @ref rcar_pfc_group_t
 * @param pin - GPIO pin, see @ref rcar_pfc_pin_t
 * @return 0 if successful 
 */
int pfcSetNoPull(rcar_pfc_group_t grp, rcar_pfc_pin_t pin);

#ifdef __cplusplus
}
#endif
/** @} */
#endif /* R_PFC_API_H */
