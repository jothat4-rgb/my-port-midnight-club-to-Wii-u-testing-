/*
 * Compile probe using the project's real generated-code runtime template.
 *
 * This is still a synthetic test, not Midnight Club 3 generated code. It
 * exercises the exact RECOMP_TLS, MEM32, PUSH32, POP32 and BSWAP32 definitions
 * used by translated functions, so the PowerPC compiler checks the template
 * rather than only a hand-written substitute.
 *
 * IMPORTANT: Successful compilation does not make MEM32 endian-safe. The
 * template currently dereferences uint32_t directly; on big-endian PowerPC
 * that reads guest little-endian bytes in the wrong order. This probe exists
 * to establish the compiler baseline before we design that conversion.
 */
#include <stddef.h>
#include <stdint.h>

#include "../xboxrecomp/templates/runtime/recomp_types.h"

ptrdiff_t g_xbox_mem_offset;

RECOMP_TLS uint32_t g_eax, g_ecx, g_edx, g_esp;
RECOMP_TLS uint32_t g_ebx, g_esi, g_edi;

void wiiu_recomp_template_probe(uint32_t guest_stack_va,
                               uint32_t guest_data_va,
                               uint32_t value)
{
    uint32_t loaded = MEM32(guest_data_va);
    PUSH32(guest_stack_va, loaded ^ value);
    POP32(guest_stack_va, g_eax);
    g_ecx = BSWAP32(g_eax);
}
