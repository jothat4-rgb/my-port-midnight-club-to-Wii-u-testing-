/*
 * Optimized PowerPC code-generation probe for xbox_guest_memory_le.h.
 *
 * Build twice: once with the header's default volatile byte accesses, and
 * once with RECOMP_MEM_VOLATILE defined empty. Compare probe_poll32 in the
 * resulting assembly: the volatile version must reload guest bytes on each
 * loop iteration; the non-volatile version is expected to permit hoisting.
 *
 * This is a compiler/code-generation probe only. It does not execute on Wii U
 * and does not establish MMIO, atomic, or full runtime correctness.
 */
#include <stdint.h>
#include "xbox_guest_memory_le.h"

#if defined(__GNUC__)
#define PROBE_NOINLINE __attribute__((noinline, used))
#else
#define PROBE_NOINLINE
#endif

/* Keep a simple poll loop so volatile semantics are visible to the optimizer. */
PROBE_NOINLINE
uint32_t probe_poll32(RECOMP_MEM_VOLATILE uint8_t *p)
{
    while (xbox_le_read32(p) == 0u) {
        /* Deliberately empty: do not add a compiler memory barrier here. */
    }
    return xbox_le_read32(p);
}

/* Deliberately unaligned offsets: these must lower to byte-safe operations. */
PROBE_NOINLINE
uint32_t probe_read32_offset1(RECOMP_MEM_VOLATILE uint8_t *p)
{
    return xbox_le_read32(p + 1);
}

PROBE_NOINLINE
uint32_t probe_read32_offset3(RECOMP_MEM_VOLATILE uint8_t *p)
{
    return xbox_le_read32(p + 3);
}

PROBE_NOINLINE
uint64_t probe_read64_offset1(RECOMP_MEM_VOLATILE uint8_t *p)
{
    return xbox_le_read64(p + 1);
}

PROBE_NOINLINE
void probe_write32_offset3(RECOMP_MEM_VOLATILE uint8_t *p, uint32_t value)
{
    xbox_le_write32(p + 3, value);
}

PROBE_NOINLINE
void probe_write64_offset1(RECOMP_MEM_VOLATILE uint8_t *p, uint64_t value)
{
    xbox_le_write64(p + 1, value);
}

PROBE_NOINLINE
float probe_float_roundtrip(RECOMP_MEM_VOLATILE uint8_t *p, float value)
{
    xbox_le_writef(p + 1, value);
    return xbox_le_readf(p + 1);
}

PROBE_NOINLINE
double probe_double_roundtrip(RECOMP_MEM_VOLATILE uint8_t *p, double value)
{
    xbox_le_writed(p + 3, value);
    return xbox_le_readd(p + 3);
}
