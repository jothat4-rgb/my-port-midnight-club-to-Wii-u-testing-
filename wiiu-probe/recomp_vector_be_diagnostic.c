/*
 * Big-endian PowerPC diagnostic for the current production vector helpers.
 *
 * This is deliberately an EXPECTED-DEFECT detector, not a passing semantic
 * test for the old implementation. Run under qemu-ppc: exit 0 only when the
 * current RecompXmm/RecompMmx memory helpers exhibit the known byte-order
 * mismatch. After the production helpers are fixed, replace this baseline
 * with positive assertions that require all four checks to be false.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define RECOMP_GENERATED_CODE 1
#include "recomp_types.h"

ptrdiff_t g_xbox_mem_offset;
static uint8_t guest_bytes[128];

int main(void)
{
    const uint8_t one_le[4] = { 0x00, 0x00, 0x80, 0x3F };
    const uint8_t mmx_le[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    RecompXmm xmm;
    RecompMmx mmx, mmx_out;
    int xmm_load_bad, mmx_word_bad, xmm_store_bad, mmx_store_bad;
    int xmm_overlay_bad, mmx_overlay_bad;

#if !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_BIG_ENDIAN__
#error "This diagnostic must be compiled for a big-endian target"
#endif

    g_xbox_mem_offset = (ptrdiff_t)(uintptr_t)guest_bytes;
    memcpy(guest_bytes, one_le, sizeof one_le);
    memcpy(guest_bytes + 16, mmx_le, sizeof mmx_le);

    xmm = XMM_MEM(0);
    xmm_load_bad = (xmm.f[0] != 1.0f);

    mmx = MMX_MEM(16);
    mmx_word_bad = (mmx.uw[0] != UINT16_C(0x0201));

    xmm = XMM_ZERO();
    xmm.u[0] = UINT32_C(0x3F800000);
    memset(guest_bytes + 32, 0, 16);
    XMM_STORE(32, xmm);
    xmm_store_bad = !(guest_bytes[32] == 0x00 &&
                      guest_bytes[33] == 0x00 &&
                      guest_bytes[34] == 0x80 &&
                      guest_bytes[35] == 0x3F);

    mmx_out = MMX_ZERO();
    mmx_out.uw[0] = UINT16_C(0x1234);
    memset(guest_bytes + 48, 0, 8);
    MMX_STORE(48, mmx_out);
    mmx_store_bad = !(guest_bytes[48] == 0x34 &&
                      guest_bytes[49] == 0x12);

    /* The unions also overlay different lane widths. On BE, lane zero in
       u[0]/uw[0] occupies the high half of q[0]/q, not its low half. */
    xmm = XMM_SCALAR_BITS(UINT32_C(0x11223344));
    xmm_overlay_bad = (xmm.q[0] != UINT64_C(0x0000000011223344));
    mmx = MMX_FROM32(UINT32_C(0x11223344));
    mmx_overlay_bad = (mmx.q != UINT64_C(0x0000000011223344));

    printf("Current PPC vector-helper endian diagnostics: "
           "XMM load=%d, MMX word load=%d, XMM store=%d, MMX store=%d, "
           "XMM lane overlay=%d, MMX lane overlay=%d\\n",
           xmm_load_bad, mmx_word_bad, xmm_store_bad, mmx_store_bad,
           xmm_overlay_bad, mmx_overlay_bad);

    if (xmm_load_bad && mmx_word_bad && xmm_store_bad && mmx_store_bad &&
        xmm_overlay_bad && mmx_overlay_bad) {
        puts("CONFIRMED: current XMM/MMX memory helpers do not preserve Xbox LE bytes on BE PPC.");
        return 0;
    }

    fputs("Unexpected result: expected current big-endian mismatches were not all observed.\n",
          stderr);
    return 1;
}
