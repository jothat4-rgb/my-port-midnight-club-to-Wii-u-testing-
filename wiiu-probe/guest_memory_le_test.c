#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "recomp_guest_memory_le.h"

static int check(int ok, const char *name)
{
    if (!ok) fprintf(stderr, "FAIL: %s\n", name);
    return ok;
}

int main(void)
{
    uint8_t raw[24];
    volatile uint8_t *m = raw;
    int ok = 1;
    memset(raw, 0xCC, sizeof raw);

    /* Unaligned integer loads and stores must use Xbox little-endian order. */
    xbox_le_write16(m + 1, 0xA1B2u);
    ok &= check(raw[1] == 0xB2 && raw[2] == 0xA1, "write16 byte order");
    ok &= check(xbox_le_read16(m + 1) == 0xA1B2u, "unaligned read16");

    xbox_le_write32(m + 3, 0x12345678u);
    ok &= check(raw[3] == 0x78 && raw[4] == 0x56 &&
                raw[5] == 0x34 && raw[6] == 0x12, "write32 byte order");
    ok &= check(xbox_le_read32(m + 3) == 0x12345678u, "unaligned read32");

    xbox_le_write64(m + 5, UINT64_C(0x0123456789ABCDEF));
    ok &= check(xbox_le_read64(m + 5) == UINT64_C(0x0123456789ABCDEF),
                "unaligned read64");

    /* Check exact IEEE-754 payload round trips, not just approximate values. */
    xbox_le_writef(m + 2, -13.25f);
    ok &= check(xbox_le_readf(m + 2) == -13.25f, "float round trip");

    xbox_le_writed(m + 7, 12345.125);
    ok &= check(xbox_le_readd(m + 7) == 12345.125, "double round trip");

    /* Explicit expected byte layout is host-endian independent. */
    xbox_le_write32(m + 12, 0xDEADBEEFu);
    ok &= check(raw[12] == 0xEF && raw[13] == 0xBE &&
                raw[14] == 0xAD && raw[15] == 0xDE,
                "host-independent guest byte layout");

    if (!ok) return 1;
    puts("Xbox little-endian guest-memory tests passed.");
    return 0;
}
