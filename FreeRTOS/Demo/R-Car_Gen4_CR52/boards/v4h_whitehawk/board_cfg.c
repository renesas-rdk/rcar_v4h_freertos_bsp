/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "board_cfg.h"
#include "module_controller.h"
#include "device_tree.h"

int8_t enable_module_clock(e_module_id_t module)
{
    int8_t ret = 0;

    switch (module)
    {
        case MODULE_SCIF0:
            ret  = module_clock_enable(MSTPCR_MODULE_SCIF0, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC1_DOMAIN0, 100); // This is example. If using SCIF0, based on your SCIF0 pins I/O, enable correct PFC domain clock
            break;

        case MODULE_SCIF1:
            ret  = module_clock_enable(MSTPCR_MODULE_SCIF1, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100); // This is example. If using SCIF1, based on your SCIF1 pins I/O, enable correct PFC domain clock
            break;

        case MODULE_SCIF3:
            ret  = module_clock_enable(MSTPCR_MODULE_SCIF3, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100); // This is example. If using SCIF3, based on your SCIF3 pins I/O, enable correct PFC domain clock
            break;
        
        case MODULE_SCIF4:
            ret  = module_clock_enable(MSTPCR_MODULE_SCIF4, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC1_DOMAIN0, 100); // This is example. If using SCIF4, based on your SCIF4 pins I/O, enable correct PFC domain clock
            break;

        case MODULE_HSCIF0:
            ret  = module_clock_enable(MSTPCR_MODULE_HSCIF0, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100);
            break;

        case MODULE_HSCIF1:
            ret  = module_clock_enable(MSTPCR_MODULE_HSCIF1, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100); // This is example. If using HSCIF1, based on your HSCIF1 pins I/O, enable correct PFC domain clock
            break;

        case MODULE_HSCIF2:
            ret  = module_clock_enable(MSTPCR_MODULE_HSCIF2, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC3_DOMAIN0, 100); // This is example. If using HSCIF2, based on your HSCIF2 pins I/O, enable correct PFC domain clock
            break;
        
        case MODULE_HSCIF3:
            ret  = module_clock_enable(MSTPCR_MODULE_HSCIF3, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100); // This is example. If using HSCIF3, based on your HSCIF3 pins I/O, enable correct PFC domain clock
            break;

        case MODULE_MSIOF0:
            ret  = module_clock_enable(MSTPCR_MODULE_MSIOF0, 100);
            ret |= module_reset_release(MSTPCR_MODULE_MSIOF0, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100);
            break;

        case MODULE_MSIOF1:
            ret  = module_clock_enable(MSTPCR_MODULE_MSIOF1, 100);
            ret |= module_reset_release(MSTPCR_MODULE_MSIOF1, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100);
            break;

        case MODULE_MSIOF2:
            ret  = module_clock_enable(MSTPCR_MODULE_MSIOF2, 100);
            ret |= module_reset_release(MSTPCR_MODULE_MSIOF2, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100);
            break;

        case MODULE_I2C1:
            ret  = module_clock_enable(MSTPCR_MODULE_I2C1, 100);
            ret |= module_reset_release(MSTPCR_MODULE_I2C1, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC3_DOMAIN0, 100);
            break;

        case MODULE_I2C2:
            ret  = module_clock_enable(MSTPCR_MODULE_I2C2, 100);
            ret |= module_reset_release(MSTPCR_MODULE_I2C2, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC3_DOMAIN0, 100);
            break;

        case MODULE_CANFD2:
        case MODULE_CANFD3:
            ret  = module_clock_enable(MSTPCR_MODULE_CANFD, 100);
            ret |= module_reset_release(MSTPCR_MODULE_CANFD, 100);
            ret |= module_clock_enable(MSTPCR_MODULE_PFC1_DOMAIN0, 100);
            break;
        // case MODULE_MSIOF4:
        //     ret  = module_clock_enable(MSTPCR_MODULE_MSIOF4, 100);
        //     ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100); // This is example. If using MSIOF4, based on your MSIOF4 pins I/O, enable correct PFC domain clock
        //     break;

        // case MODULE_MSIOF5:
        //     ret  = module_clock_enable(MSTPCR_MODULE_MSIOF5, 100);
        //     ret |= module_clock_enable(MSTPCR_MODULE_PFC0_DOMAIN0, 100); // This is example. If using MSIOF5, based on your MSIOF5 pins I/O, enable correct PFC domain clock
        //     break;

        default:
            ret = -1;
            break;
    };

    return ret;
}

int8_t enable_device_modules_clock()
{
    int module_indx = 0, ret = 0;
    st_module_config_t module;
    st_module_config_t* module_list = getModuleConfigs();

    for (module_indx = 0;; module_indx++)
    {
        module = module_list[module_indx];
        if ((module.module_id == MODULE_INVALID) || (0 != ret)) {
            break;
        }

        if (module.is_enabled) {
            ret = enable_module_clock(module.module_id);
        }
    }

    return ret;
}
