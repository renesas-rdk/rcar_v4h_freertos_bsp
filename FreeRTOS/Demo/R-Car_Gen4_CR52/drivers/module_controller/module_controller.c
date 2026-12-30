/*******************************************************************************
 * 
 * Copyright (c) 2026 Renesas Electronics Corporation
 * 
 * SPDX-License-Identifier: MIT
 * 
 *******************************************************************************/

#include "module_controller.h"
#include "rcar_utils.h"

#if defined(__GNUC__)
#define WEAK_FUNC __attribute__((weak))
#else
#define WEAK_FUNC
#endif

static inline uint32_t register_read32(uintptr_t address)
{
    return *(volatile uint32_t *)address;
}

static inline void register_write32(uintptr_t address, uint32_t value)
{
    *(volatile uint32_t *)address = value;
#if defined(__aarch64__) || defined(__arm__)
    __asm__ volatile ("dsb sy" ::: "memory");
#else
    __asm__ volatile ("" ::: "memory");
#endif
}

WEAK_FUNC void reset_wait_rclk_cycles(uint32_t cycles)
{
    volatile uint32_t count;
    for (count = 0U; count < cycles; ++count)
    {
        __asm__ volatile ("" ::: "memory");
    }
}

static bool is_valid(mstpcr_t module)
{
    return (module.reg_no < CPG_REGISTER_COUNT) && (module.bit_no < 32U);
}

static module_control_result_t wait_bit_set(uintptr_t address,
                                      uint32_t mask,
                                      bool set,
                                      uint32_t timeout_ms)
{
    uint32_t timer_freq = R_UTILS_GetTimerFrequency();
    uint64_t start      = R_UTILS_GetTimerCounter();

    while (((R_UTILS_GetTimerCounter() - start)*1000/timer_freq) < timeout_ms)
    {
        const bool bit_is_set = ((register_read32(address) & mask) != 0U);
        if (bit_is_set == set)
        {
            return MODULE_CONTROL_OK;
        }
    }

    return MODULE_CONTROL_E_TIMEOUT;
}

static module_control_result_t set_clock(mstpcr_t module,
                                        bool enable,
                                        uint32_t timeout_ms)
{
    uint32_t value;
    uint32_t mask;

    if ((!is_valid(module)) || (timeout_ms == 0U))
    {
        return MODULE_CONTROL_E_PARAM;
    }

    mask = UINT32_C(1) << module.bit_no;
    value = register_read32(CPG_MSTPCR(module.reg_no));

    if (enable)
    {
        value &= ~mask; /* 0: clock supplied */
    }
    else
    {
        value |= mask;  /* 1: clock stopped */
    }

    /* Write a value to CPG register is enabled by writing the inverse of the value to CPGWPR register */
    register_write32(CPG_WPR, ~value);
    register_write32(CPG_MSTPCR(module.reg_no), value);

    /* MSTPSR uses the same polarity as MSTPCR. */
    return wait_bit_set(CPG_MSTPSR(module.reg_no), mask, !enable, timeout_ms);
}

module_control_result_t module_clock_enable(mstpcr_t module, uint32_t timeout_ms)
{
    return set_clock(module, true, timeout_ms);
}

module_control_result_t module_clock_disable(mstpcr_t module, uint32_t timeout_ms)
{
    return set_clock(module, false, timeout_ms);
}

bool module_clock_is_enabled(mstpcr_t module)
{
    if (!is_valid(module))
    {
        return false;
    }

    return (register_read32(CPG_MSTPSR(module.reg_no)) &
            (UINT32_C(1) << module.bit_no)) == 0U;
}

module_control_result_t module_reset_assert(mstpcr_t reset_id, uint32_t timeout_ms)
{
    uint32_t mask;

    if ((!is_valid(reset_id)) || (timeout_ms == 0U))
    {
        return MODULE_CONTROL_E_PARAM;
    }

    mask = UINT32_C(1) << reset_id.bit_no;

    /* Write a value to CPG register is enabled by writing the inverse of the value to CPGWPR register */
    register_write32(CPG_WPR, ~mask);
    /* SRCR is write-one-to-assert. Do not use read-modify-write. */
    register_write32(CPG_SRCR(reset_id.reg_no), mask);
    return wait_bit_set(CPG_SRCR(reset_id.reg_no), mask, true, timeout_ms);
}

module_control_result_t module_reset_release(mstpcr_t reset_id, uint32_t timeout_ms)
{
    uint32_t mask;

    if ((!is_valid(reset_id)) || (timeout_ms == 0U))
    {
        return MODULE_CONTROL_E_PARAM;
    }

    mask = UINT32_C(1) << reset_id.bit_no;

    /* UM requires waiting more than one RCLK cycle before SRSTCLR. */
    reset_wait_rclk_cycles(2U);

    /* Write a value to CPG register is enabled by writing the inverse of the value to CPGWPR register */
    register_write32(CPG_WPR, ~mask);
    /* SRSTCLR is write-one-to-release. Reserved bits remain zero. */
    register_write32(CPG_SRSTCLR(reset_id.reg_no), mask);
    return wait_bit_set(CPG_SRCR(reset_id.reg_no), mask, false, timeout_ms);
}

module_control_result_t module_reset_pulse(mstpcr_t reset_id, uint32_t timeout_ms)
{
    module_control_result_t result = module_reset_assert(reset_id, timeout_ms);
    if (result == MODULE_CONTROL_OK)
    {
        result = module_reset_release(reset_id, timeout_ms);
    }
    return result;
}
