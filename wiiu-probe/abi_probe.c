/*
 * Wii U PowerPC feasibility probe.
 *
 * This is deliberately not game code and does not include any copyrighted
 * game data. It tests only whether representative 32-bit guest-memory
 * access and dispatch code can be compiled for Wii U's PowerPC target.
 */
#include <stddef.h>
#include <stdint.h>

_Static_assert(sizeof(void *) == 4, "Expected a 32-bit Wii U pointer");
_Static_assert(sizeof(uint32_t) == 4, "Expected 32-bit uint32_t");
_Static_assert(sizeof(float) == 4, "Expected 32-bit float");

static uint32_t load_guest_u32_le(const volatile uint8_t *ram, uint32_t address)
{
    return (uint32_t)ram[address]
         | ((uint32_t)ram[address + 1] << 8)
         | ((uint32_t)ram[address + 2] << 16)
         | ((uint32_t)ram[address + 3] << 24);
}

typedef uint32_t (*guest_function)(uint32_t, uint32_t);

static uint32_t guest_add(uint32_t a, uint32_t b)
{
    return a + b;
}

static uint32_t guest_xor(uint32_t a, uint32_t b)
{
    return a ^ b;
}

static guest_function const dispatch_table[2] = {
    guest_add,
    guest_xor
};

/* Exported so the object file contains real code and a function table. */
uint32_t wiiu_ppc_probe(const volatile uint8_t *guest_ram,
                        uint32_t guest_address,
                        uint32_t left,
                        uint32_t right,
                        uint32_t operation)
{
    uint32_t guest_value = load_guest_u32_le(guest_ram, guest_address);
    guest_function fn = dispatch_table[operation & 1u];

    return fn(guest_value ^ left, right);
}
