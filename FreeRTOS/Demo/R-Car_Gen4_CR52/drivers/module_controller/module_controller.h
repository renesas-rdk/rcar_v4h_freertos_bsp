/*******************************************************************************
 * 
 * Copyright (c) 2026 Renesas Electronics Corporation
 * 
 * SPDX-License-Identifier: MIT
 * 
 *******************************************************************************/

#ifndef MODULE_CONTROLLER_H
#define MODULE_CONTROLLER_H

#include <stdbool.h>
#include "device_cfg.h"

#ifdef __cplusplus
 extern "C" {
#endif

typedef enum
{
    MODULE_CONTROL_OK = 0,
    MODULE_CONTROL_E_PARAM,
    MODULE_CONTROL_E_TIMEOUT,
    MODULE_CONTROL_E_ACCESS
} module_control_result_t;

module_control_result_t module_clock_enable(mstpcr_t module, uint32_t timeout_ms);
module_control_result_t module_clock_disable(mstpcr_t module, uint32_t timeout_ms);
bool module_clock_is_enabled(mstpcr_t module);

module_control_result_t module_reset_assert(mstpcr_t reset_id, uint32_t timeout_ms);
module_control_result_t module_reset_release(mstpcr_t reset_id, uint32_t timeout_ms);
module_control_result_t module_reset_pulse(mstpcr_t reset_id, uint32_t timeout_ms);

/* Platform hook. Override if a measured delay is required. */
void reset_wait_rclk_cycles(uint32_t cycles);

#ifdef __cplusplus
}
#endif

#endif // MODULE_CONTROLLER_H
