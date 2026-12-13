/*
 * Experimental GCC scalar_storage_order backend probe.
 *
 * This tests whether the Wii U PowerPC compiler can preserve Xbox
 * little-endian scalar layout while keeping C lvalue reads/writes.
 *
 * IMPORTANT: This is an experiment only. It is NOT the runtime backend.
 * It does not establish correctness for MMIO, atomics, every alignment,
 * or every compiler optimization. Do not enable it in a game build.
 */
#include <stdint.h>

typedef struct __attribute__((packed, scalar_storage_order("little-endian"))) {
    volatile uint8_t  u8;
    volatile uint16_t u16;
    volatile uint32_t u32;
    volatile uint64_t u64;
    volatile float    f32;
    volatile double   f64;
} XboxLeScalarProbe;

uint8_t xbox_scalar_probe_read8(const volatile void *base, uint32_t offset)
{
    const volatile XboxLeScalarProbe *p =
        (const volatile XboxLeScalarProbe *)((const volatile uint8_t *)base + offset);
    return p->u8;
}

uint16_t xbox_scalar_probe_read16(const volatile void *base, uint32_t offset)
{
    const volatile XboxLeScalarProbe *p =
        (const volatile XboxLeScalarProbe *)((const volatile uint8_t *)base + offset);
    return p->u16;
}

uint32_t xbox_scalar_probe_read32(const volatile void *base, uint32_t offset)
{
    const volatile XboxLeScalarProbe *p =
        (const volatile XboxLeScalarProbe *)((const volatile uint8_t *)base + offset);
    return p->u32;
}

uint64_t xbox_scalar_probe_read64(const volatile void *base, uint32_t offset)
{
    const volatile XboxLeScalarProbe *p =
        (const volatile XboxLeScalarProbe *)((const volatile uint8_t *)base + offset);
    return p->u64;
}

float xbox_scalar_probe_readf(const volatile void *base, uint32_t offset)
{
    const volatile XboxLeScalarProbe *p =
        (const volatile XboxLeScalarProbe *)((const volatile uint8_t *)base + offset);
    return p->f32;
}

double xbox_scalar_probe_readd(const volatile void *base, uint32_t offset)
{
    const volatile XboxLeScalarProbe *p =
        (const volatile XboxLeScalarProbe *)((const volatile uint8_t *)base + offset);
    return p->f64;
}

void xbox_scalar_probe_write16(volatile void *base, uint32_t offset, uint16_t value)
{
    volatile XboxLeScalarProbe *p =
        (volatile XboxLeScalarProbe *)((volatile uint8_t *)base + offset);
    p->u16 = value;
}

void xbox_scalar_probe_write32(volatile void *base, uint32_t offset, uint32_t value)
{
    volatile XboxLeScalarProbe *p =
        (volatile XboxLeScalarProbe *)((volatile uint8_t *)base + offset);
    p->u32 = value;
}

void xbox_scalar_probe_writef(volatile void *base, uint32_t offset, float value)
{
    volatile XboxLeScalarProbe *p =
        (volatile XboxLeScalarProbe *)((volatile uint8_t *)base + offset);
    p->f32 = value;
}

void xbox_scalar_probe_writed(volatile void *base, uint32_t offset, double value)
{
    volatile XboxLeScalarProbe *p =
        (volatile XboxLeScalarProbe *)((volatile uint8_t *)base + offset);
    p->f64 = value;
}
