#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "recomp_guest_memory_le.h"

#if defined(__GNUC__)
#define PROBE_NOINLINE __attribute__((noinline))
#else
#define PROBE_NOINLINE
#endif

/*
 * Isolated compiler probe. These helpers are not integrated into the
 * recompiler runtime or generated game code.
 */
PROBE_NOINLINE
uint32_t probe_poll_loop(const RECOMP_MEM_VOLATILE uint8_t *p)
{
    while (xbox_le_read32(p) == 0) {
        /* Intentionally empty: inspect whether loads remain in this loop. */
    }
    return xbox_le_read32(p);
}

PROBE_NOINLINE
uint64_t probe_unaligned_rw(RECOMP_MEM_VOLATILE uint8_t *p, uint64_t val64)
{
    uint16_t r16;
    uint32_t r32;
    uint64_t r64;

    xbox_le_write16(p + 1, (uint16_t)val64);
    r16 = xbox_le_read16(p + 1);

    xbox_le_write32(p + 3, (uint32_t)(val64 >> 16));
    r32 = xbox_le_read32(p + 3);

    xbox_le_write64(p + 1, val64);
    r64 = xbox_le_read64(p + 1);

    return r64 ^ ((uint64_t)r32 << 16) ^ (uint64_t)r16;
}

PROBE_NOINLINE
uint16_t probe_overlap_aliasing(RECOMP_MEM_VOLATILE uint8_t *p, uint32_t v)
{
    xbox_le_write32(p + 1, v);
    return xbox_le_read16(p + 2);
}

PROBE_NOINLINE
uint64_t probe_float_double_bits(
    RECOMP_MEM_VOLATILE uint8_t *p,
    float f,
    double d)
{
    uint32_t float_bits;
    uint64_t double_bits;

    xbox_le_writef(p + 1, f);
    f = xbox_le_readf(p + 1);

    xbox_le_writed(p + 1, d);
    d = xbox_le_readd(p + 1);

    memcpy(&float_bits, &f, sizeof float_bits);
    memcpy(&double_bits, &d, sizeof double_bits);

    return double_bits ^ ((uint64_t)float_bits << 32);
}

#ifdef RUN_HOST_PROBE_TEST

static int check(int condition, const char *name)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        return 0;
    }
    return 1;
}

static int check_float_bits(uint8_t *memory, uint32_t expected,
                            const char *name)
{
    volatile uint8_t *p = memory;
    float input;
    float output;
    uint32_t actual;

    memcpy(&input, &expected, sizeof input);
    xbox_le_writef(p + 1, input);
    output = xbox_le_readf(p + 1);
    memcpy(&actual, &output, sizeof actual);

    return check(actual == expected, name);
}

static int check_double_bits(uint8_t *memory, uint64_t expected,
                             const char *name)
{
    volatile uint8_t *p = memory;
    double input;
    double output;
    uint64_t actual;

    memcpy(&input, &expected, sizeof input);
    xbox_le_writed(p + 1, input);
    output = xbox_le_readd(p + 1);
    memcpy(&actual, &output, sizeof actual);

    return check(actual == expected, name);
}

int main(void)
{
    uint8_t raw[64];
    volatile uint8_t *p = raw;
    int ok = 1;

    memset(raw, 0xCC, sizeof raw);

    ok &= check_float_bits(raw, UINT32_C(0x80000000),
                           "float negative zero");
    ok &= check_float_bits(raw, UINT32_C(0x00000001),
                           "float smallest positive subnormal");
    ok &= check_float_bits(raw, UINT32_C(0x7FC00001),
                           "float quiet NaN payload");
    ok &= check_float_bits(raw, UINT32_C(0x7F800001),
                           "float signaling NaN payload");

    ok &= check_double_bits(raw, UINT64_C(0x8000000000000000),
                            "double negative zero");
    ok &= check_double_bits(raw, UINT64_C(0x0000000000000001),
                            "double smallest positive subnormal");
    ok &= check_double_bits(raw, UINT64_C(0x7FF8000000000001),
                            "double quiet NaN payload");
    ok &= check_double_bits(raw, UINT64_C(0x7FF0000000000001),
                            "double signaling NaN payload");

    /*
     * 0xA1B2C3D4 is stored at +1 as D4 C3 B2 A1.
     * Reading 16 bits at +2 sees C3 B2, i.e. 0xB2C3.
     */
    xbox_le_write32(p + 1, UINT32_C(0xA1B2C3D4));
    ok &= check(xbox_le_read16(p + 2) == UINT16_C(0xB2C3),
                "overlapping write32/read16 alias");

    /*
     * 0x12345678 is stored at +1 as 78 56 34 12.
     * Reading 16 bits at +2 returns 0x3456.
     */
    ok &= check(probe_overlap_aliasing(p, UINT32_C(0x12345678)) ==
                    UINT16_C(0x3456),
                "noinline overlapping alias probe");

    xbox_le_write16(p + 1, UINT16_C(0xABCD));
    ok &= check(xbox_le_read16(p + 1) == UINT16_C(0xABCD),
                "unaligned 16-bit access at +1");

    xbox_le_write32(p + 3, UINT32_C(0x12345678));
    ok &= check(xbox_le_read32(p + 3) == UINT32_C(0x12345678),
                "unaligned 32-bit access at +3");

    xbox_le_write64(p + 1, UINT64_C(0x0123456789ABCDEF));
    ok &= check(xbox_le_read64(p + 1) ==
                    UINT64_C(0x0123456789ABCDEF),
                "unaligned 64-bit access at +1");

    if (!ok) {
        return 1;
    }

    puts("Guest-memory little-endian host probe passed.");
    return 0;
}

#endif
