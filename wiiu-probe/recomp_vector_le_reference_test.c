/*
 * Portable reference for byte-backed XMM/MMX registers.
 * This is a test-only candidate representation, not production code.
 * Every lane is addressed in Xbox/x86 little-endian byte order.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "xbox_guest_memory_le.h"

typedef struct RefMmx { uint8_t bytes[8]; } RefMmx;
typedef struct RefXmm { uint8_t bytes[16]; } RefXmm;

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "FAIL %s:%d: %s\\n", __FILE__, __LINE__, #c); \
    return 1; \
} } while (0)

static uint8_t mmx_u8(const RefMmx *v, unsigned i)
{
    return xbox_le_read8(v->bytes + i);
}
static uint16_t mmx_u16(const RefMmx *v, unsigned i)
{
    return xbox_le_read16(v->bytes + i * 2u);
}
static uint32_t mmx_u32(const RefMmx *v, unsigned i)
{
    return xbox_le_read32(v->bytes + i * 4u);
}
static uint64_t mmx_u64(const RefMmx *v)
{
    return xbox_le_read64(v->bytes);
}
static void mmx_set_u8(RefMmx *v, unsigned i, uint8_t x)
{
    xbox_le_write8(v->bytes + i, x);
}
static void mmx_set_u16(RefMmx *v, unsigned i, uint16_t x)
{
    xbox_le_write16(v->bytes + i * 2u, x);
}
static void mmx_set_u32(RefMmx *v, unsigned i, uint32_t x)
{
    xbox_le_write32(v->bytes + i * 4u, x);
}
static void mmx_set_u64(RefMmx *v, uint64_t x)
{
    xbox_le_write64(v->bytes, x);
}

static RefMmx ref_mmx_paddw(RefMmx a, RefMmx b)
{
    RefMmx r;
    for (unsigned i = 0; i < 4; ++i)
        mmx_set_u16(&r, i, (uint16_t)(mmx_u16(&a, i) + mmx_u16(&b, i)));
    return r;
}
static RefMmx ref_mmx_pshufw(RefMmx a, uint32_t imm)
{
    RefMmx r;
    for (unsigned i = 0; i < 4; ++i)
        mmx_set_u16(&r, i, mmx_u16(&a, (imm >> (2u * i)) & 3u));
    return r;
}
static RefMmx ref_mmx_punpcklwd(RefMmx a, RefMmx b)
{
    RefMmx r;
    for (unsigned i = 0; i < 2; ++i) {
        mmx_set_u16(&r, i * 2u, mmx_u16(&a, i));
        mmx_set_u16(&r, i * 2u + 1u, mmx_u16(&b, i));
    }
    return r;
}
static RefMmx ref_mmx_pmaddwd(RefMmx a, RefMmx b)
{
    RefMmx r;
    for (unsigned i = 0; i < 2; ++i) {
        int32_t x0 = (int16_t)mmx_u16(&a, i * 2u);
        int32_t x1 = (int16_t)mmx_u16(&a, i * 2u + 1u);
        int32_t y0 = (int16_t)mmx_u16(&b, i * 2u);
        int32_t y1 = (int16_t)mmx_u16(&b, i * 2u + 1u);
        mmx_set_u32(&r, i, (uint32_t)(x0 * y0 + x1 * y1));
    }
    return r;
}
static uint32_t ref_mmx_pmovmskb(RefMmx a)
{
    uint32_t mask = 0;
    for (unsigned i = 0; i < 8; ++i)
        if (mmx_u8(&a, i) & 0x80u) mask |= 1u << i;
    return mask;
}

static uint32_t xmm_u32(const RefXmm *v, unsigned i)
{
    return xbox_le_read32(v->bytes + i * 4u);
}
static void xmm_set_u32(RefXmm *v, unsigned i, uint32_t x)
{
    xbox_le_write32(v->bytes + i * 4u, x);
}
static float xmm_f32(const RefXmm *v, unsigned i)
{
    return xbox_le_readf(v->bytes + i * 4u);
}
static void xmm_set_f32(RefXmm *v, unsigned i, float x)
{
    xbox_le_writef(v->bytes + i * 4u, x);
}
static uint64_t xmm_u64(const RefXmm *v, unsigned i)
{
    return xbox_le_read64(v->bytes + i * 8u);
}
static void xmm_set_u64(RefXmm *v, unsigned i, uint64_t x)
{
    xbox_le_write64(v->bytes + i * 8u, x);
}
static RefXmm ref_xmm_addps(RefXmm a, RefXmm b)
{
    RefXmm r;
    for (unsigned i = 0; i < 4; ++i)
        xmm_set_f32(&r, i, xmm_f32(&a, i) + xmm_f32(&b, i));
    return r;
}
static RefXmm ref_xmm_shufps(RefXmm a, RefXmm b, uint32_t imm)
{
    RefXmm r;
    xmm_set_u32(&r, 0, xmm_u32(&a, (imm >> 0) & 3u));
    xmm_set_u32(&r, 1, xmm_u32(&a, (imm >> 2) & 3u));
    xmm_set_u32(&r, 2, xmm_u32(&b, (imm >> 4) & 3u));
    xmm_set_u32(&r, 3, xmm_u32(&b, (imm >> 6) & 3u));
    return r;
}
static uint32_t ref_xmm_movemask(RefXmm a)
{
    uint32_t mask = 0;
    for (unsigned i = 0; i < 4; ++i)
        mask |= ((xmm_u32(&a, i) >> 31) & 1u) << i;
    return mask;
}


static RefMmx ref_mmx_punpcklbw(RefMmx a, RefMmx b)
{
    RefMmx r;
    for (unsigned i = 0; i < 4; ++i) {
        mmx_set_u8(&r, i * 2u, mmx_u8(&a, i));
        mmx_set_u8(&r, i * 2u + 1u, mmx_u8(&b, i));
    }
    return r;
}
static RefMmx ref_mmx_punpckldq(RefMmx a, RefMmx b)
{
    RefMmx r;
    mmx_set_u32(&r, 0, mmx_u32(&a, 0));
    mmx_set_u32(&r, 1, mmx_u32(&b, 0));
    return r;
}
static RefMmx ref_mmx_psadbw(RefMmx a, RefMmx b)
{
    RefMmx r = {{0}};
    uint32_t sum = 0;
    for (unsigned i = 0; i < 8; ++i) {
        int d = (int)mmx_u8(&a, i) - (int)mmx_u8(&b, i);
        sum += (uint32_t)(d < 0 ? -d : d);
    }
    mmx_set_u16(&r, 0, (uint16_t)sum);
    return r;
}
static RefMmx ref_mmx_psllq(RefMmx a, uint32_t count)
{
    RefMmx r;
    uint64_t v = mmx_u64(&a);
    mmx_set_u64(&r, count >= 64u ? 0u : v << count);
    return r;
}
static RefMmx ref_mmx_packuswb(RefMmx a, RefMmx b)
{
    RefMmx r;
    for (unsigned i = 0; i < 4; ++i) {
        int32_t av = (int16_t)mmx_u16(&a, i);
        int32_t bv = (int16_t)mmx_u16(&b, i);
        mmx_set_u8(&r, i, (uint8_t)(av < 0 ? 0 : av > 255 ? 255 : av));
        mmx_set_u8(&r, i + 4u, (uint8_t)(bv < 0 ? 0 : bv > 255 ? 255 : bv));
    }
    return r;
}
static double xmm_f64(const RefXmm *v, unsigned i)
{
    return xbox_le_readd(v->bytes + i * 8u);
}
static void xmm_set_f64(RefXmm *v, unsigned i, double x)
{
    xbox_le_writed(v->bytes + i * 8u, x);
}

int main(void)
{
    RefMmx a = {{0}}, b = {{0}}, r;
    RefXmm x = {{0}}, y = {{0}}, z;

    /* Raw byte order and all integer lane widths. */
    for (unsigned i = 0; i < 8; ++i)
        mmx_set_u8(&a, i, (uint8_t)(i + 1u));
    CHECK(mmx_u16(&a, 0) == UINT16_C(0x0201));
    CHECK(mmx_u32(&a, 0) == UINT32_C(0x04030201));
    CHECK(mmx_u64(&a) == UINT64_C(0x0807060504030201));

    for (unsigned i = 0; i < 4; ++i) {
        mmx_set_u16(&a, i, (uint16_t)(100u + i * 100u));
        mmx_set_u16(&b, i, (uint16_t)(10u + i * 10u));
    }
    r = ref_mmx_paddw(a, b);
    CHECK(mmx_u16(&r, 0) == 110u);
    CHECK(mmx_u16(&r, 1) == 220u);
    CHECK(mmx_u16(&r, 2) == 330u);
    CHECK(mmx_u16(&r, 3) == 440u);

    r = ref_mmx_pshufw(a, UINT32_C(0x1B));
    CHECK(mmx_u16(&r, 0) == mmx_u16(&a, 3));
    CHECK(mmx_u16(&r, 1) == mmx_u16(&a, 2));
    CHECK(mmx_u16(&r, 2) == mmx_u16(&a, 1));
    CHECK(mmx_u16(&r, 3) == mmx_u16(&a, 0));

    r = ref_mmx_punpcklwd(a, b);
    CHECK(mmx_u16(&r, 0) == mmx_u16(&a, 0));
    CHECK(mmx_u16(&r, 1) == mmx_u16(&b, 0));
    CHECK(mmx_u16(&r, 2) == mmx_u16(&a, 1));
    CHECK(mmx_u16(&r, 3) == mmx_u16(&b, 1));

    for (unsigned i = 0; i < 4; ++i) {
        mmx_set_u16(&a, i, (uint16_t)(i + 1u));
        mmx_set_u16(&b, i, (uint16_t)(i + 5u));
    }
    r = ref_mmx_pmaddwd(a, b);
    CHECK(mmx_u32(&r, 0) == 17u);
    CHECK(mmx_u32(&r, 1) == 53u);

    for (unsigned i = 0; i < 8; ++i)
        mmx_set_u8(&a, i, (uint8_t)((i & 1u) ? 0x7Fu : 0x80u));
    CHECK(ref_mmx_pmovmskb(a) == UINT32_C(0x55));

    mmx_set_u64(&a, UINT64_C(0x0123456789ABCDEF));
    CHECK(mmx_u64(&a) == UINT64_C(0x0123456789ABCDEF));

    /* XMM packed float lanes, shuffle, sign mask, and qword overlay. */
    for (unsigned i = 0; i < 4; ++i) {
        xmm_set_f32(&x, i, (float)(i + 1u));
        xmm_set_f32(&y, i, 10.0f * (float)(i + 1u));
    }
    z = ref_xmm_addps(x, y);
    CHECK(xmm_f32(&z, 0) == 11.0f && xmm_f32(&z, 3) == 44.0f);

    for (unsigned i = 0; i < 4; ++i)
        xmm_set_u32(&x, i, UINT32_C(0x100) + i);
    for (unsigned i = 0; i < 4; ++i)
        xmm_set_u32(&y, i, UINT32_C(0xA00) + i);
    z = ref_xmm_shufps(x, y, UINT32_C(0x1B));
    CHECK(xmm_u32(&z, 0) == xmm_u32(&x, 3));
    CHECK(xmm_u32(&z, 1) == xmm_u32(&x, 2));
    CHECK(xmm_u32(&z, 2) == xmm_u32(&y, 1));
    CHECK(xmm_u32(&z, 3) == xmm_u32(&y, 0));

    xmm_set_u32(&x, 0, UINT32_C(0x80000000));
    xmm_set_u32(&x, 1, UINT32_C(0x00000000));
    xmm_set_u32(&x, 2, UINT32_C(0xFFFFFFFF));
    xmm_set_u32(&x, 3, UINT32_C(0x7FFFFFFF));
    CHECK(ref_xmm_movemask(x) == 5u);

    xmm_set_u64(&x, 0, UINT64_C(0x1122334455667788));
    xmm_set_u64(&x, 1, UINT64_C(0x99AABBCCDDEEFF00));
    CHECK(xmm_u32(&x, 0) == UINT32_C(0x55667788));
    CHECK(xmm_u32(&x, 1) == UINT32_C(0x11223344));
    CHECK(xmm_u64(&x, 0) == UINT64_C(0x1122334455667788));


    /* Additional MMX unpack, absolute-difference, shift and saturating pack. */
    for (unsigned i = 0; i < 8; ++i) {
        mmx_set_u8(&a, i, (uint8_t)(i + 1u));
        mmx_set_u8(&b, i, (uint8_t)(20u + i));
    }
    r = ref_mmx_punpcklbw(a, b);
    CHECK(mmx_u8(&r, 0) == 1u && mmx_u8(&r, 1) == 20u);
    CHECK(mmx_u8(&r, 6) == 4u && mmx_u8(&r, 7) == 23u);

    mmx_set_u32(&a, 0, UINT32_C(0x11223344));
    mmx_set_u32(&b, 0, UINT32_C(0xAABBCCDD));
    r = ref_mmx_punpckldq(a, b);
    CHECK(mmx_u32(&r, 0) == UINT32_C(0x11223344));
    CHECK(mmx_u32(&r, 1) == UINT32_C(0xAABBCCDD));

    for (unsigned i = 0; i < 8; ++i) {
        mmx_set_u8(&a, i, (uint8_t)(i * 10u));
        mmx_set_u8(&b, i, (uint8_t)(i * 10u + (i % 2u ? 3u : 5u)));
    }
    r = ref_mmx_psadbw(a, b);
    CHECK(mmx_u16(&r, 0) == 32u);
    for (unsigned i = 1; i < 4; ++i) CHECK(mmx_u16(&r, i) == 0u);

    mmx_set_u64(&a, UINT64_C(0x0102030405060708));
    r = ref_mmx_psllq(a, 8u);
    CHECK(mmx_u64(&r) == UINT64_C(0x0203040506070800));
    r = ref_mmx_psllq(a, 64u);
    CHECK(mmx_u64(&r) == 0u);

    mmx_set_u16(&a, 0, (uint16_t)-1);
    mmx_set_u16(&a, 1, 0u);
    mmx_set_u16(&a, 2, 255u);
    mmx_set_u16(&a, 3, 300u);
    mmx_set_u16(&b, 0, 1u);
    mmx_set_u16(&b, 1, 2u);
    mmx_set_u16(&b, 2, 3u);
    mmx_set_u16(&b, 3, 4u);
    r = ref_mmx_packuswb(a, b);
    CHECK(mmx_u8(&r, 0) == 0u && mmx_u8(&r, 1) == 0u);
    CHECK(mmx_u8(&r, 2) == 255u && mmx_u8(&r, 3) == 255u);
    CHECK(mmx_u8(&r, 4) == 1u && mmx_u8(&r, 7) == 4u);

    /* Explicit XMM double/qword overlay, both 64-bit lanes. */
    xmm_set_f64(&x, 0, 1.5);
    xmm_set_f64(&x, 1, -2.25);
    CHECK(xmm_f64(&x, 0) == 1.5 && xmm_f64(&x, 1) == -2.25);
    CHECK(xmm_u64(&x, 0) == UINT64_C(0x3FF8000000000000));
    CHECK(xmm_u64(&x, 1) == UINT64_C(0xC002000000000000));

    puts("PASS: byte-backed XMM/MMX lane reference on this host");
    return 0;
}
