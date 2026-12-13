/*
 * Isolated guest-accessor and strict-coherency probe.
 * Test-only: does not include or modify production runtime headers.
 *
 * All guest atomics share one lock, regardless of alignment. With
 * RECOMP_ATOMIC_STRICT_ALL_MEM, every public accessor width shares it too.
 */
#include <stdint.h>
#include <stddef.h>
#include <string.h>

volatile int probe_guest_memory_lock = 0;
static volatile uint8_t probe_guest_memory[128];

static void probe_lock(void)
{
    while (__atomic_exchange_n(&probe_guest_memory_lock, 1, __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&probe_guest_memory_lock, __ATOMIC_RELAXED)) {
        }
    }
}

static void probe_unlock(void)
{
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    __atomic_store_n(&probe_guest_memory_lock, 0, __ATOMIC_RELEASE);
}

/* Private unlocked little-endian byte primitives. */
static uint8_t raw_rd8(uint32_t a) { return probe_guest_memory[a]; }
static uint16_t raw_rd16(uint32_t a)
{
    return (uint16_t)((uint16_t)raw_rd8(a) |
                      ((uint16_t)raw_rd8(a + 1u) << 8));
}
static uint32_t raw_rd32(uint32_t a)
{
    return (uint32_t)raw_rd8(a) |
           ((uint32_t)raw_rd8(a + 1u) << 8) |
           ((uint32_t)raw_rd8(a + 2u) << 16) |
           ((uint32_t)raw_rd8(a + 3u) << 24);
}
static uint64_t raw_rd64(uint32_t a)
{
    return (uint64_t)raw_rd32(a) | ((uint64_t)raw_rd32(a + 4u) << 32);
}
static void raw_wr8(uint32_t a, uint8_t v) { probe_guest_memory[a] = v; }
static void raw_wr16(uint32_t a, uint16_t v)
{
    raw_wr8(a, (uint8_t)v);
    raw_wr8(a + 1u, (uint8_t)(v >> 8));
}
static void raw_wr32(uint32_t a, uint32_t v)
{
    raw_wr8(a, (uint8_t)v);
    raw_wr8(a + 1u, (uint8_t)(v >> 8));
    raw_wr8(a + 2u, (uint8_t)(v >> 16));
    raw_wr8(a + 3u, (uint8_t)(v >> 24));
}
static void raw_wr64(uint32_t a, uint64_t v)
{
    raw_wr32(a, (uint32_t)v);
    raw_wr32(a + 4u, (uint32_t)(v >> 32));
}

#if defined(RECOMP_ATOMIC_STRICT_ALL_MEM)
#define ACCESS_RD(type, name, raw) \
    static type name(uint32_t a) { type v; probe_lock(); v = raw(a); probe_unlock(); return v; }
#define ACCESS_WR(type, name, raw) \
    static void name(uint32_t a, type v) { probe_lock(); raw(a, v); probe_unlock(); }
#else
#define ACCESS_RD(type, name, raw) \
    static type name(uint32_t a) { return raw(a); }
#define ACCESS_WR(type, name, raw) \
    static void name(uint32_t a, type v) { raw(a, v); }
#endif

ACCESS_RD(uint8_t, guest_rd8, raw_rd8)
ACCESS_RD(uint16_t, guest_rd16, raw_rd16)
ACCESS_RD(uint32_t, guest_rd32, raw_rd32)
ACCESS_RD(uint64_t, guest_rd64, raw_rd64)
ACCESS_WR(uint8_t, guest_wr8, raw_wr8)
ACCESS_WR(uint16_t, guest_wr16, raw_wr16)
ACCESS_WR(uint32_t, guest_wr32, raw_wr32)
ACCESS_WR(uint64_t, guest_wr64, raw_wr64)

static float guest_rdf(uint32_t a)
{
    uint32_t bits = guest_rd32(a);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}
static double guest_rdd(uint32_t a)
{
    uint64_t bits = guest_rd64(a);
    double value;
    memcpy(&value, &bits, sizeof value);
    return value;
}
static void guest_wrf(uint32_t a, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    guest_wr32(a, bits);
}
static void guest_wrd(uint32_t a, double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    guest_wr64(a, bits);
}

/* Every LOCK-like operation uses the same lock, aligned or unaligned. */
static uint32_t guest_atomic_add32(uint32_t a, uint32_t add)
{
    uint32_t old;
    probe_lock();
    old = raw_rd32(a);
    raw_wr32(a, old + add);
    probe_unlock();
    return old;
}
static uint32_t guest_atomic_cas32(uint32_t a, uint32_t compare,
                                   uint32_t replacement)
{
    uint32_t old;
    probe_lock();
    old = raw_rd32(a);
    if (old == compare)
        raw_wr32(a, replacement);
    probe_unlock();
    return old;
}

/* Keep externally visible PPC entry points for assembly inspection. */
__attribute__((used, noinline))
uint32_t probe_export_atomic_add32(uint32_t a, uint32_t v)
{
    return guest_atomic_add32(a, v);
}
__attribute__((used, noinline))
uint32_t probe_export_atomic_cas32(uint32_t a, uint32_t c, uint32_t v)
{
    return guest_atomic_cas32(a, c, v);
}
__attribute__((used, noinline))
uint32_t probe_export_guest_rd32(uint32_t a) { return guest_rd32(a); }
__attribute__((used, noinline))
void probe_export_guest_wr32(uint32_t a, uint32_t v) { guest_wr32(a, v); }
__attribute__((used, noinline))
uint64_t probe_export_guest_scalar(uint32_t a, uint8_t b, uint16_t h,
                                   uint64_t q, float f, double d)
{
    guest_wr8(a, b);
    guest_wr16(a + 1u, h);
    guest_wr64(a + 3u, q);
    guest_wrf(a + 11u, f);
    guest_wrd(a + 15u, d);
    return (uint64_t)guest_rd8(a) + (uint64_t)guest_rd16(a + 1u) +
           guest_rd64(a + 3u) + (uint64_t)guest_rdf(a + 11u) +
           (uint64_t)guest_rdd(a + 15u);
}

#ifndef PROBE_COMPILE_ONLY
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdatomic.h>

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "FAIL %s:%d: %s\\n", __FILE__, __LINE__, #c); \
    return 1; } } while (0)

typedef struct Worker {
    uint32_t address;
    unsigned iterations;
} Worker;

static void *atomic_increment_worker(void *opaque)
{
    Worker *w = (Worker *)opaque;
    for (unsigned i = 0; i < w->iterations; ++i)
        (void)guest_atomic_add32(w->address, 1);
    return NULL;
}

#if defined(RECOMP_ATOMIC_STRICT_ALL_MEM)
typedef struct PollState {
    uint32_t address;
    atomic_int done;
    atomic_int failed;
} PollState;

static void *poll_worker(void *opaque)
{
    PollState *s = (PollState *)opaque;
    uint32_t previous = 0;
    while (!atomic_load_explicit(&s->done, memory_order_acquire)) {
        uint32_t current = guest_rd32(s->address);
        if (current < previous)
            atomic_store_explicit(&s->failed, 1, memory_order_release);
        previous = current;
    }
    return NULL;
}

static void *atomic_writer_worker(void *opaque)
{
    PollState *s = (PollState *)opaque;
    for (unsigned i = 0; i < 100000; ++i)
        (void)guest_atomic_add32(s->address, 1);
    atomic_store_explicit(&s->done, 1, memory_order_release);
    return NULL;
}
#endif

int main(void)
{
    pthread_t threads[4];
    Worker workers[4];
    const uint32_t addresses[2] = { 8u, 9u };

    guest_wr8(0u, UINT8_C(0x5A));
    CHECK(guest_rd8(0u) == UINT8_C(0x5A));
    guest_wr16(1u, UINT16_C(0xA1B2));
    CHECK(guest_rd16(1u) == UINT16_C(0xA1B2));
    guest_wr32(3u, UINT32_C(0x12345678));
    CHECK(guest_rd32(3u) == UINT32_C(0x12345678));
    guest_wr64(5u, UINT64_C(0x0123456789ABCDEF));
    CHECK(guest_rd64(5u) == UINT64_C(0x0123456789ABCDEF));
    guest_wrf(17u, -0.0f);
    { uint32_t bits = guest_rd32(17u); CHECK(bits == UINT32_C(0x80000000)); }
    CHECK(guest_rdf(17u) == 0.0f && (guest_rd32(17u) >> 31) == 1u);
    guest_wrd(21u, 12345.125);
    CHECK(guest_rdd(21u) == 12345.125);

    /* Concurrent LOCK operations: same lock for aligned and unaligned. */
    for (unsigned mode = 0; mode < 2; ++mode) {
        uint32_t a = addresses[mode];
        guest_wr32(a, 0);
        for (unsigned i = 0; i < 4; ++i) {
            workers[i].address = a;
            workers[i].iterations = 25000;
            CHECK(pthread_create(&threads[i], NULL,
                                 atomic_increment_worker, &workers[i]) == 0);
        }
        for (unsigned i = 0; i < 4; ++i)
            CHECK(pthread_join(threads[i], NULL) == 0);
        CHECK(guest_rd32(a) == UINT32_C(100000));
    }

    guest_wr32(40u, UINT32_C(0x11223344));
    CHECK(guest_atomic_cas32(40u, UINT32_C(0x11223344),
                             UINT32_C(0xAABBCCDD)) ==
          UINT32_C(0x11223344));
    CHECK(guest_rd32(40u) == UINT32_C(0xAABBCCDD));
    CHECK(guest_atomic_cas32(40u, 7u, 9u) == UINT32_C(0xAABBCCDD));
    CHECK(guest_rd32(40u) == UINT32_C(0xAABBCCDD));

#if defined(RECOMP_ATOMIC_STRICT_ALL_MEM)
    {
        PollState state;
        pthread_t reader, writer;
        state.address = 48u;
        atomic_init(&state.done, 0);
        atomic_init(&state.failed, 0);
        guest_wr32(state.address, 0);
        CHECK(pthread_create(&reader, NULL, poll_worker, &state) == 0);
        CHECK(pthread_create(&writer, NULL, atomic_writer_worker, &state) == 0);
        CHECK(pthread_join(writer, NULL) == 0);
        CHECK(pthread_join(reader, NULL) == 0);
        CHECK(atomic_load_explicit(&state.failed, memory_order_acquire) == 0);
        CHECK(guest_rd32(state.address) == UINT32_C(100000));
    }
#endif

    puts("PASS: guest accessors, shared-lock atomics, and strict-mode polling");
    return 0;
}
#endif
