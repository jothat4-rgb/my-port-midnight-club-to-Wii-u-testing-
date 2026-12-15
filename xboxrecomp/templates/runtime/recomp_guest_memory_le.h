/*
 * Production Xbox guest-memory endian helpers.
 *
 * Xbox memory is little-endian. These byte-based helpers preserve that
 * layout on both little-endian and big-endian hosts, including unaligned
 * guest addresses. They deliberately do not perform MMIO routing or atomic
 * read/modify/write operations; those remain separate paths.
 *
 * Keep these helpers independently testable before replacing the legacy
 * MEM* lvalue macros. Generated code currently assigns to MEM16/MEM32, so
 * translator store rewriting must be integrated before those macros change.
 */
#ifndef RECOMP_GUEST_MEMORY_LE_H
#define RECOMP_GUEST_MEMORY_LE_H

#include <stdint.h>
#include <string.h>

#ifndef RECOMP_MEM_VOLATILE
#define RECOMP_MEM_VOLATILE volatile
#endif

static inline uint8_t xbox_le_read8(const RECOMP_MEM_VOLATILE uint8_t *p)
{
    return p[0];
}

static inline uint16_t xbox_le_read16(const RECOMP_MEM_VOLATILE uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint32_t xbox_le_read32(const RECOMP_MEM_VOLATILE uint8_t *p)
{
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static inline uint64_t xbox_le_read64(const RECOMP_MEM_VOLATILE uint8_t *p)
{
    return (uint64_t)xbox_le_read32(p) |
           ((uint64_t)xbox_le_read32(p + 4) << 32);
}

static inline void xbox_le_write8(RECOMP_MEM_VOLATILE uint8_t *p, uint8_t v)
{
    p[0] = v;
}

static inline void xbox_le_write16(RECOMP_MEM_VOLATILE uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static inline void xbox_le_write32(RECOMP_MEM_VOLATILE uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static inline void xbox_le_write64(RECOMP_MEM_VOLATILE uint8_t *p, uint64_t v)
{
    xbox_le_write32(p, (uint32_t)v);
    xbox_le_write32(p + 4, (uint32_t)(v >> 32));
}

static inline float xbox_le_readf(const RECOMP_MEM_VOLATILE uint8_t *p)
{
    uint32_t bits = xbox_le_read32(p);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static inline double xbox_le_readd(const RECOMP_MEM_VOLATILE uint8_t *p)
{
    uint64_t bits = xbox_le_read64(p);
    double value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static inline void xbox_le_writef(RECOMP_MEM_VOLATILE uint8_t *p, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    xbox_le_write32(p, bits);
}

static inline void xbox_le_writed(RECOMP_MEM_VOLATILE uint8_t *p, double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    xbox_le_write64(p, bits);
}

#endif
