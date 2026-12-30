/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * Copyright (c) 2015 Xilinx, Inc.
 * Copyright (c) 2020 eForce Co., Ltd.
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file  helper.c
 * @brief libmetal bring-up and tear-down.
 */

#include <metal/log.h>
#include <metal/sys.h>

#include "platform_info.h"

/**
 * @brief  Initialise libmetal.
 * @retval 0 on success, negative errno otherwise
 */
int init_system(void)
{
    struct metal_init_params metal_param = METAL_INIT_DEFAULTS;

    if (g_verbose) {
        metal_param.log_level = METAL_LOG_DEBUG;
    }

    return metal_init(&metal_param);
}

/**
 * @brief Release libmetal.
 */
void cleanup_system(void)
{
    metal_finish();
}
