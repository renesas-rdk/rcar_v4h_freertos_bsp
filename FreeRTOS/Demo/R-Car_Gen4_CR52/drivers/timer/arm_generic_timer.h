/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#ifndef ARM_GENERIC_TIMER_H
#define ARM_GENERIC_TIMER_H

#include "cmsis_rcar.h"

#define CNTFRQ_READ()         __get_CNTFRQ()
#define CNTFRQ_WRITE(v)       __set_CNTFRQ(v)

/* ARM Generic Physical Timer */
#define CNTPCT_READ()         __get_CNTPCT()
#define CNTP_CTL_WRITE(v)     __set_CNTP_CTL(v)
#define CNTP_CVAL_READ()      __get_CNTP_CVAL()
#define CNTP_CVAL_WRITE(v)    __set_CNTP_CVAL(v)

#endif // ARM_GENERIC_TIMER_H
