/*
 * Standalone Wii U PowerPC feasibility probe for Xbox guest atomics and MMX
 * lane ordering. This is deliberately independent of recomp_types.h: it tests
 * the proposed primitives without changing the production runtime.
 */
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define PROBE_BSWAP32(v) __builtin_bswap32((uint32_t)(v))
#else
#define PROBE_BSWAP32(v) ((uint32_t)(v))
#endif

static volatile uint32_t g_unaligned_atomic_lock;

static uint32_t guest_load_le32_bytes(const volatile uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void guest_store_le32_bytes(volatile uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* Test-only aligned implementation: native atomic reservation operates on
 * the raw host word; byte-swap at the boundary to preserve Xbox LE values. */
static uint32_t probe_atomic_add32(volatile void *address, uint32_t add)
{
    if (((uintptr_t)address & 3u) == 0) {
        volatile uint32_t *raw = (volatile uint32_t *)address;
        uint32_t expected = __atomic_load_n(raw, __ATOMIC_RELAXED);
        for (;;) {
            uint32_t guest_old = PROBE_BSWAP32(expected);
            uint32_t desired = PROBE_BSWAP32(guest_old + add);
            if (__atomic_compare_exchange_n(raw, &expected, desired, 0,
                                            __ATOMIC_SEQ_CST,
                                            __ATOMIC_SEQ_CST))
                return guest_old;
        }
    }

    while (__atomic_exchange_n(&g_unaligned_atomic_lock, 1,
                               __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&g_unaligned_atomic_lock, __ATOMIC_RELAXED)) { }
    }
    uint32_t old = guest_load_le32_bytes((const volatile uint8_t *)address);
    guest_store_le32_bytes((volatile uint8_t *)address, old + add);
    __atomic_store_n(&g_unaligned_atomic_lock, 0, __ATOMIC_RELEASE);
    return old;
}

static uint32_t probe_atomic_cas32(volatile void *address,
                                   uint32_t compare, uint32_t value)
{
    if (((uintptr_t)address & 3u) == 0) {
        volatile uint32_t *raw = (volatile uint32_t *)address;
        uint32_t expected = __atomic_load_n(raw, __ATOMIC_RELAXED);
        for (;;) {
            uint32_t guest_old = PROBE_BSWAP32(expected);
            if (guest_old != compare)
                return guest_old;
            uint32_t desired = PROBE_BSWAP32(value);
            if (__atomic_compare_exchange_n(raw, &expected, desired, 0,
                                            __ATOMIC_SEQ_CST,
                                            __ATOMIC_SEQ_CST))
                return guest_old;
        }
    }

    while (__atomic_exchange_n(&g_unaligned_atomic_lock, 1,
                               __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&g_unaligned_atomic_lock, __ATOMIC_RELAXED)) { }
    }
    uint32_t old = guest_load_le32_bytes((const volatile uint8_t *)address);
    if (old == compare)
        guest_store_le32_bytes((volatile uint8_t *)address, value);
    __atomic_store_n(&g_unaligned_atomic_lock, 0, __ATOMIC_RELEASE);
    return old;
}

/* Match the byte-oriented storage contract of the runtime's RecompMmx union.
 * Never rely on native-endian .w/.d/.q union members for guest lane values. */
typedef union ProbeMmx {
    uint8_t ub[8];
    uint16_t w[4];
    uint32_t d[2];
    uint64_t q;
} ProbeMmx;

static uint16_t probe_mmx_get_u16(const ProbeMmx *v, unsigned lane)
{
    const uint8_t *p = &v->ub[lane * 2u];
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void probe_mmx_set_u16(ProbeMmx *v, unsigned lane, uint16_t x)
{
    v->ub[lane * 2u] = (uint8_t)x;
    v->ub[lane * 2u + 1u] = (uint8_t)(x >> 8);
}

static void probe_mmx_paddw(ProbeMmx *dst, const ProbeMmx *a,
                            const ProbeMmx *b)
{
    for (unsigned i = 0; i < 4; ++i)
        probe_mmx_set_u16(dst, i,
                          (uint16_t)(probe_mmx_get_u16(a, i) +
                                     probe_mmx_get_u16(b, i)));
}


/* Exported wrappers keep the test primitives visible in the PPC object and
 * make it possible to inspect the generated reservation-loop instructions. */
__attribute__((used, noinline))
uint32_t probe_export_atomic_add32(volatile void *p, uint32_t v)
{
    return probe_atomic_add32(p, v);
}

__attribute__((used, noinline))
uint32_t probe_export_atomic_cas32(volatile void *p, uint32_t cmp, uint32_t v)
{
    return probe_atomic_cas32(p, cmp, v);
}

__attribute__((used, noinline))
void probe_export_mmx_paddw(ProbeMmx *d, const ProbeMmx *a,
                            const ProbeMmx *b)
{
    probe_mmx_paddw(d, a, b);
}

#ifndef PROBE_COMPILE_ONLY
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "FAIL %s:%d: %s\\n", __FILE__, __LINE__, #c); \
    return 1; } } while (0)

typedef struct ThreadArgs {
    volatile void *ptr;
    unsigned iterations;
} ThreadArgs;

static void *increment_thread(void *opaque)
{
    ThreadArgs *a = (ThreadArgs *)opaque;
    for (unsigned i = 0; i < a->iterations; ++i)
        (void)probe_atomic_add32(a->ptr, 1);
    return NULL;
}

static int test_atomic_at(volatile uint8_t *p)
{
    guest_store_le32_bytes(p, UINT32_C(0x10203040));
    CHECK(probe_atomic_add32(p, 2) == UINT32_C(0x10203040));
    CHECK(guest_load_le32_bytes(p) == UINT32_C(0x10203042));
    CHECK(probe_atomic_cas32(p, UINT32_C(0x10203042),
                             UINT32_C(0xA1B2C3D4)) ==
          UINT32_C(0x10203042));
    CHECK(guest_load_le32_bytes(p) == UINT32_C(0xA1B2C3D4));
    CHECK(probe_atomic_cas32(p, 7, 9) == UINT32_C(0xA1B2C3D4));
    CHECK(guest_load_le32_bytes(p) == UINT32_C(0xA1B2C3D4));
    return 0;
}

int main(void)
{
    _Alignas(16) uint8_t memory[32] = {0};
    CHECK(test_atomic_at(memory + 8) == 0); /* aligned path */
    CHECK(test_atomic_at(memory + 9) == 0); /* unaligned lock path */

    /* Concurrent increments exercise each path independently. */
    for (unsigned mode = 0; mode < 2; ++mode) {
        volatile uint8_t *p = memory + (mode ? 17 : 16);
        pthread_t threads[4];
        ThreadArgs args = { p, 20000 };
        guest_store_le32_bytes(p, 0);
        for (unsigned i = 0; i < 4; ++i)
            CHECK(pthread_create(&threads[i], NULL, increment_thread,
                                 &args) == 0);
        for (unsigned i = 0; i < 4; ++i)
            CHECK(pthread_join(threads[i], NULL) == 0);
        CHECK(guest_load_le32_bytes(p) == 80000);
    }

    ProbeMmx a = {{0}}, b = {{0}}, result = {{0}};
    const uint8_t av[8] = {1,0, 2,0, 3,0, 4,0};
    const uint8_t bv[8] = {10,0, 20,0, 30,0, 40,0};
    memcpy(a.ub, av, sizeof av);
    memcpy(b.ub, bv, sizeof bv);
    probe_mmx_paddw(&result, &a, &b);
    CHECK(probe_mmx_get_u16(&result, 0) == 11);
    CHECK(probe_mmx_get_u16(&result, 1) == 22);
    CHECK(probe_mmx_get_u16(&result, 2) == 33);
    CHECK(probe_mmx_get_u16(&result, 3) == 44);
    CHECK(result.ub[0] == 11 && result.ub[1] == 0);
    CHECK(result.ub[6] == 44 && result.ub[7] == 0);

    puts("PASS: aligned/unaligned guest atomic semantics and MMX LE lane order");
    return 0;
}
#endif
