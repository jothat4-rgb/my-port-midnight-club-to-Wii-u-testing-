/*
 * Tests the ACTUAL RecompXmm/RecompMmx helpers in recomp_types.h.
 * Host execution checks functional behavior on little-endian.
 * PowerPC builds compile every exercised path; this is not a Wii U runtime test.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "recomp_types.h"

ptrdiff_t g_xbox_mem_offset;
static uint8_t guest_backing[256];

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "FAIL %s:%d: %s\\n", __FILE__, __LINE__, #c); \
    return 1; \
} } while (0)

static void set_u32_le(unsigned offset, uint32_t v)
{
    guest_backing[offset + 0] = (uint8_t)v;
    guest_backing[offset + 1] = (uint8_t)(v >> 8);
    guest_backing[offset + 2] = (uint8_t)(v >> 16);
    guest_backing[offset + 3] = (uint8_t)(v >> 24);
}

static void set_u16_le(unsigned offset, uint16_t v)
{
    guest_backing[offset + 0] = (uint8_t)v;
    guest_backing[offset + 1] = (uint8_t)(v >> 8);
}

static __attribute__((used)) int test_xmm_guest_memory(void)
{
    RecompXmm x;
    const uint32_t fbits[4] = {
        UINT32_C(0x3F800000), UINT32_C(0x40000000),
        UINT32_C(0x40400000), UINT32_C(0x40800000)
    };
    for (unsigned i = 0; i < 4; ++i)
        set_u32_le(i * 4, fbits[i]);

    x = XMM_MEM(0);
    CHECK(x.f[0] == 1.0f);
    CHECK(x.f[1] == 2.0f);
    CHECK(x.f[2] == 3.0f);
    CHECK(x.f[3] == 4.0f);

    memset(guest_backing + 32, 0, 16);
    XMM_STORE(32, x);
    for (unsigned i = 0; i < 16; ++i)
        CHECK(guest_backing[32 + i] == guest_backing[i]);

    {
        RecompXmm halves = XMM_ZERO();
        recomp_xmm_load_half(&halves, 0, 0);
        recomp_xmm_load_half(&halves, 8, 1);
        CHECK(halves.f[0] == 1.0f && halves.f[1] == 2.0f);
        CHECK(halves.f[2] == 3.0f && halves.f[3] == 4.0f);
        memset(guest_backing + 48, 0, 16);
        recomp_xmm_store_half(48, halves, 0);
        recomp_xmm_store_half(56, halves, 1);
        for (unsigned i = 0; i < 16; ++i)
            CHECK(guest_backing[48 + i] == guest_backing[i]);
    }
    return 0;
}

static __attribute__((used)) int test_mmx_guest_memory_and_lanes(void)
{
    RecompMmx a, b, sum, shuffled;
    for (unsigned i = 0; i < 8; ++i)
        guest_backing[80 + i] = (uint8_t)(i + 1u);

    a = MMX_MEM(80);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(a.ub[i] == (uint8_t)(i + 1u));
    CHECK(a.uw[0] == UINT16_C(0x0201));
    CHECK(a.uw[1] == UINT16_C(0x0403));
    CHECK(a.ud[0] == UINT32_C(0x04030201));

    memset(guest_backing + 96, 0, 8);
    MMX_STORE(96, a);
    for (unsigned i = 0; i < 8; ++i)
        CHECK(guest_backing[96 + i] == (uint8_t)(i + 1u));

    /* Word arithmetic, shuffle, insert/extract, and dword unpack. */
    for (unsigned i = 0; i < 4; ++i) {
        a.uw[i] = (uint16_t)(100u + i);
        b.uw[i] = (uint16_t)(10u + i);
    }
    sum = MMX_PADDW(a, b);
    for (unsigned i = 0; i < 4; ++i)
        CHECK(sum.uw[i] == (uint16_t)(110u + 2u * i));

    shuffled = MMX_PSHUFW(a, UINT32_C(0x1B));
    CHECK(shuffled.uw[0] == a.uw[3]);
    CHECK(shuffled.uw[1] == a.uw[2]);
    CHECK(shuffled.uw[2] == a.uw[1]);
    CHECK(shuffled.uw[3] == a.uw[0]);

    a = MMX_PINSRW(a, UINT32_C(0xBEEF), 2);
    CHECK(MMX_PEXTRW(a, 2) == UINT32_C(0xBEEF));

    a.ud[0] = UINT32_C(0x11223344);
    a.ud[1] = UINT32_C(0x55667788);
    b.ud[0] = UINT32_C(0xAABBCCDD);
    b.ud[1] = UINT32_C(0xEEFF0011);
    sum = MMX_PUNPCKLDQ(a, b);
    CHECK(sum.ud[0] == a.ud[0]);
    CHECK(sum.ud[1] == b.ud[0]);
    return 0;
}

static __attribute__((used)) int test_xmm_lane_helpers(void)
{
    RecompXmm a = XMM_ZERO(), b = XMM_ZERO(), r;
    a.u[0] = 0x10; a.u[1] = 0x20; a.u[2] = 0x30; a.u[3] = 0x40;
    b.u[0] = 0xA0; b.u[1] = 0xB0; b.u[2] = 0xC0; b.u[3] = 0xD0;
    r = XMM_SHUFFLE(a, b, UINT32_C(0x1B));
    CHECK(r.u[0] == a.u[3]);
    CHECK(r.u[1] == a.u[2]);
    CHECK(r.u[2] == b.u[1]);
    CHECK(r.u[3] == b.u[0]);
    CHECK(XMM_MOVEMASK(XMM_SCALAR_BITS(UINT32_C(0x80000000))) == 1u);
    return 0;
}

/* Keep the complete paths visible to the Wii U PowerPC compiler. */
__attribute__((used, noinline))
uint32_t probe_xmm_roundtrip(uint32_t addr)
{
    RecompXmm x = XMM_MEM(addr);
    XMM_STORE(addr + 16u, x);
    return x.u[0] ^ x.u[1] ^ x.u[2] ^ x.u[3];
}
__attribute__((used, noinline))
uint32_t probe_mmx_roundtrip(uint32_t addr)
{
    RecompMmx x = MMX_MEM(addr);
    MMX_STORE(addr + 8u, x);
    return x.ud[0] ^ x.ud[1];
}
__attribute__((used, noinline))
uint32_t probe_mmx_ops(uint32_t addr)
{
    RecompMmx a = MMX_MEM(addr);
    RecompMmx b = MMX_MEM(addr + 8u);
    RecompMmx r = MMX_PADDW(a, b);
    r = MMX_PSHUFW(r, UINT32_C(0x1B));
    r = MMX_PINSRW(r, UINT32_C(0xCAFE), 1);
    return MMX_PEXTRW(r, 1);
}

#ifndef PROBE_COMPILE_ONLY
int main(void)
{
    g_xbox_mem_offset = (ptrdiff_t)(uintptr_t)guest_backing;
    memset(guest_backing, 0, sizeof guest_backing);
    CHECK(test_xmm_guest_memory() == 0);
    CHECK(test_mmx_guest_memory_and_lanes() == 0);
    CHECK(test_xmm_lane_helpers() == 0);
    puts("PASS: actual RecompXmm/RecompMmx host helper tests");
    return 0;
}
#endif
