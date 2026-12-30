/*
 * Copyright (C) 2019-2020 Renesas Electronics Europe Ltd. All Rights Reserved.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "portmacro.h"
#include "interrupts.h"

#include "cmsis_rcar.h"
#include "mpu.h"
#include "state-manager/r_state_manager.h"
#include "memory_map/memory_map.h"
#include "tcm.h"
#include "serial/r_serial.h"
#include "pfc/r_pfc_api.h"
#include "board_cfg.h"
#include "rcar_utils.h"

#define SILENT_CONSOLE_ON                 (1U)
#ifndef BSP_STARTUP_DELAY_MS
#define BSP_STARTUP_DELAY_MS              (0U)
#endif

extern const unsigned int __bss_start__;
extern const unsigned int __bss_end__;
extern const unsigned int _STACK_SIZE;

extern char _RAM_START;
extern const uint32_t _RAM_SIZE;
extern const uint32_t _TCM_SIZE;

extern uint32_t __tcm_start__, __tcm_end__;
extern const uint32_t __kernel_region_start__, __kernel_region_end__;
extern const uint32_t __ro_region_end__;

extern uint32_t __CONFIG_SILENT_CONSOLE__ __attribute__((weak)); /* Weak linker symbol for log control, NULL if not defined in linker script */
extern void __libc_init_array(void) ;

static int init_linker_symbols_check(void)
{
#if (TCM_ENABLE == 1)
    if (((uint32_t)&__kernel_region_start__ != 0u) &&
        ((uint32_t)&__kernel_region_end__   != 0u) &&
        ((uint32_t)&__tcm_start__           != 0u) &&
        ((uint32_t)&__tcm_end__             != 0u) &&
        ((uint32_t)&_TCM_SIZE               != 0u) &&
        ((uint32_t)&__kernel_region_end__ > (uint32_t)&__kernel_region_start__) &&
        ((uint32_t)&__tcm_end__           > (uint32_t)&__tcm_start__))
    {
        return 1;
    }
    return 0;
#else
    return 0;
#endif
}

static int range_overlap64(uint32_t b1, uint32_t s1, uint32_t b2, uint32_t s2)
{
    uint64_t e1 = (uint64_t)b1 + s1;
    uint64_t e2 = (uint64_t)b2 + s2;
    return ((uint64_t)b1 < e2) && ((uint64_t)b2 < e1);
}

#define FREERTOS_FIRMWARE_MPU_REGIONS     (4U)

static void mpu_validate_memmap(uint32_t dram_base, uint32_t dram_size)
{
    const uint32_t n = sizeof(RCAR_MEMMORY_ARR) / sizeof(RCAR_MEMMORY_ARR[0]);

    /* To check whether number of memory regions exceed maximum MPU allowed regions */
    if ((n + FREERTOS_FIRMWARE_MPU_REGIONS) > ARM_MPU_Get_Number_Of_Regions()) { for (;;) { __NOP(); } }

    for (uint32_t i = 0; i < n; i++) {
        uint32_t bi = RCAR_MEMMORY_ARR[i].mem_addr.base_address;
        uint32_t si = RCAR_MEMMORY_ARR[i].mem_addr.size;

        /* ARM MPU setup (PRBAR/PRLAR registers) requires
           both region start address (si) and end address (bi | si) are aligned 64 for correctness setup.
           This operation to check align 64 and size of memory region */
        if (((bi | si) & 0x3FU) != 0U || si == 0U)       { for (;;) { __NOP(); } }
        
        /* To check memory region is overlapped with FreeRTOS firmware */
        if (range_overlap64(bi, si, dram_base, dram_size)) { for (;;) { __NOP(); } }

        /* To check current memory region is overlapped with next memory region */
        for (uint32_t j = i + 1U; j < n; j++) {
            if (range_overlap64(bi, si,
                    RCAR_MEMMORY_ARR[j].mem_addr.base_address,
                    RCAR_MEMMORY_ARR[j].mem_addr.size)) { for (;;) { __NOP(); } }
        }
    }
}

static void MPU_Setup(void)
{
    uint8_t ret = 0;
    uint32_t text_end = (uint32_t)&__kernel_region_end__;

    mpu_validate_memmap((uint32_t)&_RAM_START, (uint32_t)&_RAM_SIZE);

    MPU_Init();

#if (TCM_ENABLE == 1)    
    if (init_linker_symbols_check()) 
    {
        ret |= MPU_SetRegion(REGION_TCM_ATTR((uint32_t) &__tcm_start__, (uint32_t) &_TCM_SIZE));
    } else {
        text_end = (uint32_t)&__tcm_end__; /* included padding + .tcm.* */
    }
#else
    text_end = (uint32_t)&__tcm_end__;
#endif

    /* Setup MPU regions for FreeRTOS execution */
    ret |= MPU_SetRegion(REGION_RAM_TEXT_ATTR((uint32_t) &__kernel_region_start__, text_end - (uint32_t) &__kernel_region_start__));                          /* RO + EX */
    ret |= MPU_SetRegion(REGION_RAM_RO_ATTR ((uint32_t) &__tcm_end__, (uint32_t) &__ro_region_end__ - (uint32_t) &__tcm_end__));                              /* RO + XN */
    ret |= MPU_SetRegion(REGION_RAM_ATTR ((uint32_t) &__ro_region_end__, (uint32_t)&_RAM_START + (uint32_t)&_RAM_SIZE - (uint32_t) &__ro_region_end__));      /* RW + XN */

    if (ret != 0U) {
        /* Set MPU region index FAIL. Exceeded number of MPU regions supported */
        for (;;)
        {
            __NOP();
        }
    } 

    for (int i = 0; i < sizeof(RCAR_MEMMORY_ARR)/sizeof(st_memory_region_t); i++) {
        switch (RCAR_MEMMORY_ARR[i].attr) {
            case DEVICE_ATTR:
                ret = MPU_SetRegion(REGION_DEVICE_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            case RAM_ATTR:
                ret = MPU_SetRegion(REGION_RAM_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            case RAM_NOCACHE_ATTR:
                ret = MPU_SetRegion(REGION_RAM_NOCACHE_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            case RAM_TEXT_ATTR:
                ret = MPU_SetRegion(REGION_RAM_TEXT_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            case RAM_RO_ATTR:
                ret = MPU_SetRegion(REGION_RAM_RO_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            case SRAM_ATTR:
                ret = MPU_SetRegion(REGION_SRAM_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            case FLASH_ATTR:
                ret = MPU_SetRegion(REGION_FLASH_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            case TCM_ATTR:
                ret = MPU_SetRegion(REGION_TCM_ATTR(RCAR_MEMMORY_ARR[i].mem_addr.base_address, RCAR_MEMMORY_ARR[i].mem_addr.size));
                break;

            default:
                /* Set MPU region index FAIL. Memory attribute isn't supported */
                for (;;)
                {
                    __NOP();
                }
			    break;
        }

        if (ret != 0U) {
            /* Set MPU region index FAIL. Exceeded number of MPU regions supported */
            for (;;)
            {
                __NOP();
            }
        }
    }

    /* Enable MPU */
    MPU_Enable();
}

__STATIC_INLINE void bss_init(unsigned int* section_begin, unsigned int* section_end)
{
  // Iterate and clear word by word.
  // It is assumed that the pointers are word aligned.
  unsigned int *p = section_begin;
    while (p < section_end) {
    *p++ = 0;
    }
}

#define BSP_CPCAR_CP_ENABLE             (0x00F00000)
#define BSP_FPEXC_EN_ENABLE             (0x40000000)

static void FPU_Enable(void)
{
    uint32_t apacr;
    uint32_t fpexc;

    /* Enables cp10 and cp11 accessing */
    apacr  = __get_CPACR();
    apacr |= BSP_CPCAR_CP_ENABLE;
    __set_CPACR(apacr);
    __ISB();

    /* Enables the FPU */
    fpexc  = __get_FPEXC();
    fpexc |= BSP_FPEXC_EN_ENABLE;
    __set_FPEXC(fpexc);
    __ISB();

}

/* Enable data and instruction cache in SVC mode */
void EnableCache(void)
{
    __DSB();

    L1C_InvalidateDCacheAll();
    __DSB();                        /* DSB is mandatory for cache set/way */
    __ISB();

    L1C_InvalidateICacheAll();      /* ICIALLU + DSB + ISB */
    L1C_InvalidateBP();             /* BPIALL  + DSB + ISB */

    L1C_EnableICache();             /* SCTLR.I + ISB */
    L1C_EnableDCache();             /* SCTLR.C + ISB */
    __DSB();
    __ISB();
}

static void EnablePMU(void)
{
    uint32_t value;

    /* Enable PMU and reset event and cycle counters */
    value = ((uint32_t)1 << 0)  // E: All counters are enabled.
          | ((uint32_t)1 << 2); // C: Reset cycle counter.
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 0" :: "r"(value));

    // Enable cycle counter (counter 31)
    value = ((uint32_t)1 << 31);
    __asm__ volatile ("mcr p15, 0, %0, c9, c12, 1" :: "r"(value));
}

void SystemInit(void)
{
#if (BSP_STARTUP_DELAY_MS > 0)
    /* Let Linux finish booting before this firmware touches the shared window */
    R_UTILS_DelayMs(BSP_STARTUP_DELAY_MS);
#endif

#if defined(CONFIG_FPU) && defined(CONFIG_CPU_HAS_VFP)
    FPU_Enable();
#endif

    /* Setup MPU */
    MPU_Setup();

#if (CACHE_ENABLE == 1)
    EnableCache(); 
#endif

    /* Clear bss */
    bss_init((unsigned int *)&__bss_start__, (unsigned int *)&__bss_end__);

#if (TCM_ENABLE == 1)   
    if (init_linker_symbols_check()) 
    {
        st_memory_t info_osal = R_UTILS_GetMemoryRegionInfo(OSAL, 0);
        volatile uint32_t *osal_mem = (volatile uint32_t *)info_osal.base_address;
        memcpy((void *)osal_mem, &__tcm_start__, (size_t)&_TCM_SIZE);

        // Configuration for TCM region B.
        ConfigureTCM(RCAR_TCM_B, (uint32_t)&__tcm_start__, RCAR_TCM_SIZE_32KB);

        // Enable TCM region B at EL1.
        ControlTCM(RCAR_TCM_B, RCAR_TCM_EL1, RCAR_TCM_ENABLE);

        memcpy(&__tcm_start__, (void *)osal_mem, (size_t)&_TCM_SIZE);
        memset((void *)osal_mem, 0, (size_t)&_TCM_SIZE);
    }
#endif

    EnablePMU();
    __libc_init_array();
    portDISABLE_INTERRUPTS();

    /* Enable clock for modules in board */
    (void)enable_device_modules_clock();

    /* Init UART */
    if ((uint32_t)&__CONFIG_SILENT_CONSOLE__ == SILENT_CONSOLE_ON)
    {
        R_SERIAL_SetLogState(LOG_OFF);
    }
    else {
        (void)R_SERIAL_PortInit(UART_ID);
    }

    Irq_Setup();

    // if (R_StateManager_Init() != 0) {
    //     printf("Error: Failed to init State Manager.\r\n");
    //     return;
    // }
}

void assert_func(const char *file, int line, const char *func)
{
    printf("ASSERT! File \"%s\", Line \"%d\", Function \"%s\" \n", file, line, func);
    for (;;)
    {
        __NOP();
    }
}
