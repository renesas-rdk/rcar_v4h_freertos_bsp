/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "pwm/r_pwm.h"
#include "device_cfg.h"

static inline uint32_t pwm_read(rcar_pwm_t *pwm, uint32_t reg)
{
    return *(volatile uint32_t *)(pwm->base + reg);
}

static inline void pwm_write(rcar_pwm_t *pwm,
                             uint32_t reg,
                             uint32_t val)
{
    *(volatile uint32_t *)(pwm->base + reg) = val;
}

static void pwm_update(rcar_pwm_t *pwm,
                       uint32_t reg,
                       uint32_t mask,
                       uint32_t value)
{
    uint32_t tmp;

    tmp = pwm_read(pwm, reg);
    tmp &= ~mask;
    tmp |= (value & mask);

    pwm_write(pwm, reg, tmp);
}

static int pwm_get_division(rcar_pwm_t *pwm,
                            uint32_t period_ns)
{
    uint64_t div;
    uint64_t tmp;
    uint32_t shift;

    div = (uint64_t)RCAR_PWM_MAX_CYCLE * NSEC_PER_SEC;

    tmp = ((uint64_t)period_ns * pwm->clk_hz + div - 1U) / div;

    shift = 0;

    while ((1ULL << shift) < tmp)
        shift++;

    return (shift <= RCAR_PWM_MAX_DIVISION) ?
            (int)shift : -1;
}

static void pwm_set_clock_control(rcar_pwm_t *pwm,
                                  uint32_t div)
{
    uint32_t val;

    val = pwm_read(pwm, RCAR_PWMCR);

    val &= ~(RCAR_PWMCR_CCMD |
             RCAR_PWMCR_CC0_MASK);

    if (div & 1U)
        val |= RCAR_PWMCR_CCMD;

    div >>= 1;

    val |= (div << RCAR_PWMCR_CC0_SHIFT);

    pwm_write(pwm, RCAR_PWMCR, val);
}

static int pwm_set_counter(rcar_pwm_t *pwm,
                           uint32_t div,
                           uint32_t duty_ns,
                           uint32_t period_ns)
{
    uint64_t tmp;
    uint32_t cyc;
    uint32_t ph;

    tmp =
        ((uint64_t)period_ns * pwm->clk_hz) /
        (NSEC_PER_SEC << div);

    if (tmp > 0x3FFU)
        tmp = 0x3FFU;

    cyc = ((uint32_t)tmp << RCAR_PWMCNT_CYC0_SHIFT);

    tmp =
        ((uint64_t)duty_ns * pwm->clk_hz) /
        (NSEC_PER_SEC << div);

    if (tmp > 0x3FFU)
        tmp = 0x3FFU;

    ph = ((uint32_t)tmp << RCAR_PWMCNT_PH0_SHIFT);

    if ((cyc == 0U) || (ph == 0U))
        return -1;

    pwm_write(pwm, RCAR_PWMCNT,
              cyc | ph);

    return 0;
}

int R_PWM_Init(rcar_pwm_t *pwm,
               uintptr_t base,
               uint32_t clk_hz)
{
    pwm->base   = base;
    pwm->clk_hz = clk_hz;

    return 0;
}

int R_PWM_Set(rcar_pwm_t *pwm,
              const rcar_pwm_cfg_t *cfg)
{
    int div;
    int ret;

    div = pwm_get_division(pwm,
                           cfg->period_ns);

    if (div < 0)
        return div;

    pwm_update(pwm,
               RCAR_PWMCR,
               RCAR_PWMCR_SYNC,
               RCAR_PWMCR_SYNC);

    ret = pwm_set_counter(pwm,
                          div,
                          cfg->duty_ns,
                          cfg->period_ns);

    if (ret == 0)
        pwm_set_clock_control(pwm, div);

    pwm_update(pwm,
               RCAR_PWMCR,
               RCAR_PWMCR_SYNC,
               0);

    return ret;
}

int R_PWM_Enable(rcar_pwm_t *pwm)
{
    uint32_t val;

    val = pwm_read(pwm, RCAR_PWMCNT);

    if ((val & RCAR_PWMCNT_CYC0_MASK) == 0U)
        return -1;

    if ((val & RCAR_PWMCNT_PH0_MASK) == 0U)
        return -1;

    pwm_update(pwm,
               RCAR_PWMCR,
               RCAR_PWMCR_EN0,
               RCAR_PWMCR_EN0);

    return 0;
}

void R_PWM_Disable(rcar_pwm_t *pwm)
{
    pwm_update(pwm,
               RCAR_PWMCR,
               RCAR_PWMCR_EN0,
               0);
}