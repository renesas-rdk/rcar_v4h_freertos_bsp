/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#ifndef R_PWM_H
#define R_PWM_H

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    uintptr_t base;
    uint32_t  clk_hz;
} rcar_pwm_t;

typedef struct
{
    uint32_t period_ns;
    uint32_t duty_ns;
} rcar_pwm_cfg_t;

int R_PWM_Init(rcar_pwm_t *pwm,
               uintptr_t base,
               uint32_t clk_hz);

int R_PWM_Set(rcar_pwm_t *pwm,
              const rcar_pwm_cfg_t *cfg);

int R_PWM_Enable(rcar_pwm_t *pwm);

void R_PWM_Disable(rcar_pwm_t *pwm);

#endif /* R_PWM_H*/
