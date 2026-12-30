/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */


#ifndef R_MMIO_COMMON_H
#define R_MMIO_COMMON_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "device_cfg.h"

static inline uint8_t mmio_read8(uintptr_t base, uint32_t offset)
{
    return *(volatile uint8_t *)(base + offset);
}

static inline uint16_t mmio_read16(uintptr_t base, uint32_t offset)
{
    return *(volatile uint16_t *)(base + offset);
}

static inline uint32_t mmio_read32(uintptr_t base, uint32_t offset)
{
    return *(volatile uint32_t *)(base + offset);
}

static inline void mmio_write8(uintptr_t base,
                               uint32_t offset,
                               uint8_t value)
{
    *(volatile uint8_t *)(base + offset) = value;
}

static inline void mmio_write16(uintptr_t base,
                                uint32_t offset,
                                uint16_t value)
{
    *(volatile uint16_t *)(base + offset) = value;
}

static inline void mmio_write16_masked(uintptr_t base,
                                      uint32_t offset,
                                      uint16_t value,
                                      uint16_t mask)
{
    volatile uint16_t *reg = (volatile uint16_t *)(base + offset);
    uint16_t current = *reg;
    current = (current & ~mask) | (value & mask);
    *reg = current;
}

static inline void mmio_write32(uintptr_t base,
                                uint32_t offset,
                                uint32_t value)
{
    *(volatile uint32_t *)(base + offset) = value;
}

static inline void mmio_write32_masked(uintptr_t base,
                                     uint32_t offset,
                                     uint32_t value,
                                     uint32_t mask)
{
    volatile uint32_t *reg = (volatile uint32_t *)(base + offset);
    uint32_t current = *reg;
    current = (current & ~mask) | (value & mask);
    *reg = current;
}


#ifdef __cplusplus
}
#endif

#endif /* R_MMIO_COMMON_H */